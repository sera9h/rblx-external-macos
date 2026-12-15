// @limnixz
#![allow(non_upper_case_globals, non_snake_case)]

use std::fs;
use std::io::{BufRead, BufReader, Read, Write};
use std::net::{SocketAddr, TcpStream};
#[cfg(target_os = "macos")]
use std::process::{Child, Command, Stdio};
use std::path::PathBuf;
use std::sync::atomic::{AtomicBool, AtomicI32, AtomicU64, Ordering};
use std::sync::{Mutex, OnceLock};
use std::time::Duration;
use tauri::{Emitter, Manager};

mod tray;

static app: OnceLock<tauri::AppHandle> = OnceLock::new();
static hitRects: Mutex<Vec<[f64; 4]>> = Mutex::new(Vec::new());
static overlayActive: AtomicBool = AtomicBool::new(false);
static mouseCapture: AtomicBool = AtomicBool::new(false);
static mouseEventsDirty: AtomicBool = AtomicBool::new(true);
static textInputWanted: AtomicBool = AtomicBool::new(false);
static pointerMode: AtomicI32 = AtomicI32::new(0);
static watchGeneration: AtomicU64 = AtomicU64::new(0);
#[cfg(target_os = "macos")]
static backend: Mutex<Option<Child>> = Mutex::new(None);

#[cfg(target_os = "macos")]
unsafe extern "C" {
    fn kill(pid: i32, signal: i32) -> i32;
}

#[cfg(target_os = "macos")]
fn backend_path() -> Result<PathBuf, String> {
    let exe = std::env::current_exe().map_err(|error| error.to_string())?;
    let folder = exe.parent().ok_or("app path has no parent folder")?;
    let bundled = folder.join("backend");
    if bundled.is_file() {
        return Ok(bundled);
    }

    for folder in folder.ancestors() {
        let dev = folder.join("backend/build/backend");
        if dev.is_file() {
            return Ok(dev);
        }
    }

    Err("backend executable was not found".into())
}

#[cfg(target_os = "macos")]
fn start_backend() -> Result<(), String> {
    let mut child = backend.lock().map_err(|error| error.to_string())?;
    if child.as_mut().is_some_and(|process| process.try_wait().ok().flatten().is_none()) {
        return Ok(());
    }

    let path = backend_path()?;
    *child = Some(
        Command::new(path)
            .stdin(Stdio::null())
            .stdout(Stdio::null())
            .stderr(Stdio::null())
            .spawn()
            .map_err(|error| error.to_string())?,
    );
    Ok(())
}

#[cfg(target_os = "macos")]
fn stop_backend() {
    let Ok(mut child) = backend.lock() else {
        return;
    };
    let Some(mut process) = child.take() else {
        return;
    };

    unsafe { kill(process.id() as i32, 15) };
    for _ in 0..50 {
        if process.try_wait().ok().flatten().is_some() {
            return;
        }
        std::thread::sleep(Duration::from_millis(100));
    }
    let _ = process.kill();
    let _ = process.wait();
}

fn external_config_path(
    app_handle: &tauri::AppHandle,
) -> Result<PathBuf, Box<dyn std::error::Error>> {
    let documents = app_handle.path().document_dir()?;
    let path = documents
        .join("Seraph")
        .join("External")
        .join("Configs")
        .join("config.jsonc");
    // migrate old settings
    let previous = documents
        .join("Noxium")
        .join("External")
        .join("Configs")
        .join("config.jsonc");
    if !path.exists() && previous.exists() {
        if let Some(parent) = path.parent() {
            let _ = fs::create_dir_all(parent);
        }
        let _ = fs::copy(&previous, &path);
    }
    Ok(path)
}

#[cfg(target_os = "macos")]
unsafe extern "C" {
    fn rbxContentRect(out: *mut f64, id: *mut u32, needsOrder: *mut bool, below: *mut bool, focused: *mut bool) -> bool;
    fn orderWindow(window: *mut std::ffi::c_void, id: u32, below: bool, focused: bool);
    fn orderOut(window: *mut std::ffi::c_void);
    fn makeOverlay(window: *mut std::ffi::c_void);
    fn setTextInput(window: *mut std::ffi::c_void, active: bool);
    fn mouseLocation(window: *mut std::ffi::c_void, x: *mut f64, y: *mut f64) -> bool;
    fn setMouseEvents(window: *mut std::ffi::c_void, enabled: bool);
    fn setPointerCursor(cursor: i32);
    fn startAltTap(callback: extern "C" fn());
    fn setRightShiftCallback(callback: extern "C" fn());
    fn mouseButtons() -> i32;
    fn requestPermissions() -> i32;
}

extern "C" fn hitTest(x: f64, y: f64) -> bool {
    if !overlayActive.load(Ordering::Relaxed) {
        return false;
    }
    hitRects
        .lock()
        .unwrap()
        .iter()
        .any(|&[rx, ry, rw, rh]| x >= rx && x <= rx + rw && y >= ry && y <= ry + rh)
}

// right shift shows / hides the menu window (the UI handles the toggle itself)
extern "C" fn onRightShift() {
    if let Some(handle) = app.get() {
        let _ = handle.emit("seraph-toggle-ui", ());
    }
}

extern "C" fn onLeftAlt() {
    if let Some(handle) = app.get() {
        let _ = handle.emit("seraph-left-alt", ());
    }
}

#[cfg(target_os = "macos")]
fn followRoblox(window: tauri::WebviewWindow) {
    std::thread::spawn(move || {
        let _ = window.unmaximize();
        let mut last = [0.0f64; 4];
        let mut shown = false;
        let mut startupBoundsSynced = false;
        let mut lastFocus = None;
        loop {
            std::thread::sleep(Duration::from_millis(16));
            let Ok(nsWindow) = window.ns_window() else {
                continue;
            };
            let nsWindow = nsWindow as usize;
            let mut rect = [0.0f64; 4];
            let mut id = 0u32;
            let mut needsOrder = false;
            let mut below = false;
            let mut focused = false;
            let found = unsafe { rbxContentRect(rect.as_mut_ptr(), &mut id, &mut needsOrder, &mut below, &mut focused) };
            if !found {
                overlayActive.store(false, Ordering::Relaxed);
                if shown {
                    shown = false;
                    lastFocus = None;
                    let _ = window.run_on_main_thread(move || unsafe {
                        orderOut(nsWindow as *mut std::ffi::c_void)
                    });
                }
                startupBoundsSynced = false;
                continue;
            }

            if tray::overlayHidden.load(Ordering::Relaxed) {
                overlayActive.store(false, Ordering::Relaxed);
                if shown {
                    shown = false;
                    lastFocus = None;
                    let _ = window.run_on_main_thread(move || unsafe {
                        orderOut(nsWindow as *mut std::ffi::c_void)
                    });
                }
                startupBoundsSynced = false;
                continue;
            }

            if rect != last {
                let [rx, ry, rw, rh] = rect;
                let position = window.set_position(tauri::LogicalPosition::new(rx, ry));
                let size = window.set_size(tauri::LogicalSize::new(rw, rh));
                if let Err(error) = &position {
                    eprintln!("overlay position update failed: {error}");
                }
                if let Err(error) = &size {
                    eprintln!("overlay size update failed: {error}");
                }
                if position.is_ok() || size.is_ok() {
                    mouseEventsDirty.store(true, Ordering::Relaxed);
                }
                if position.is_ok() && size.is_ok() {
                    last = rect;
                }
            }
            overlayActive.store(true, Ordering::Relaxed);

            if !shown
                || !startupBoundsSynced
                || lastFocus != Some(focused)
                || (!focused && needsOrder)
            {
                let _ = window.run_on_main_thread(move || {
                    unsafe { orderWindow(nsWindow as *mut std::ffi::c_void, id, below, focused) }
                });
            }
            if !startupBoundsSynced {
                let [rx, ry, rw, rh] = rect;
                let position = window.set_position(tauri::LogicalPosition::new(rx, ry));
                let size = window.set_size(tauri::LogicalSize::new(rw, rh));
                if let Err(error) = &position {
                    eprintln!("overlay startup position update failed: {error}");
                }
                if let Err(error) = &size {
                    eprintln!("overlay startup size update failed: {error}");
                }
                if position.is_ok() || size.is_ok() {
                    mouseEventsDirty.store(true, Ordering::Relaxed);
                }
                startupBoundsSynced = position.is_ok() && size.is_ok();
                if startupBoundsSynced {
                    last = rect;
                }
            }
            shown = true;
            lastFocus = Some(focused);
        }
    });
}

#[cfg(target_os = "macos")]
fn watchMouse(window: tauri::WebviewWindow) {
    std::thread::spawn(move || {
        let mut enabled = false;
        let mut lastPoint = None;
        let mut wasPressed = false;
        loop {
            std::thread::sleep(Duration::from_millis(12));
            let Ok(nsWindow) = window.ns_window() else {
                continue;
            };
            let nsWindow = nsWindow as usize;
            let mut point = [0.0f64; 2];
            let active = overlayActive.load(Ordering::Relaxed) && !tray::overlayHidden.load(Ordering::Relaxed);
            let hasPoint = active && unsafe { mouseLocation(nsWindow as *mut std::ffi::c_void, &mut point[0], &mut point[1]) };
            let pointerMoved = hasPoint && lastPoint != Some(point);
            if pointerMoved {
                lastPoint = Some(point);
                if let Some(handle) = app.get() {
                    let _ = handle.emit("seraph-hover", point);
                }
            } else if !hasPoint && lastPoint.take().is_some() {
                if let Some(handle) = app.get() {
                    let _ = handle.emit("seraph-hover", [-1.0, -1.0]);
                }
            }

            let inside = hasPoint && hitTest(point[0], point[1]);
            let next = active && (mouseCapture.load(Ordering::Relaxed) || inside);
            let pressed = active && unsafe { mouseButtons() } & 0b11 != 0;
            let outsideClick = pressed && !wasPressed && !inside;
            wasPressed = pressed;
            if outsideClick {
                if let Some(handle) = app.get() {
                    let _ = handle.emit("seraph-outside-click", ());
                }
            }
            let dirty = mouseEventsDirty.swap(false, Ordering::Relaxed);
            let releaseTextInput = outsideClick && textInputWanted.load(Ordering::Relaxed);
            if next == enabled && !dirty && !releaseTextInput {
                continue;
            }

            let wasEnabled = enabled;
            enabled = next;
            let releaseTextInput = releaseTextInput && textInputWanted.swap(false, Ordering::Relaxed);
            let _ = window.run_on_main_thread(move || unsafe {
                setMouseEvents(nsWindow as *mut std::ffi::c_void, next);
                if releaseTextInput {
                    setTextInput(nsWindow as *mut std::ffi::c_void, false);
                }
            });
            if wasEnabled && !next {
                if let Some(handle) = app.get() {
                    let _ = handle.emit("seraph-outside-ui", ());
                }
            }
        }
    });
}

#[tauri::command]
fn set_text_input(window: tauri::WebviewWindow, active: bool) {
    textInputWanted.store(active, Ordering::Relaxed);
    mouseEventsDirty.store(true, Ordering::Relaxed);
    #[cfg(target_os = "macos")]
    if let Ok(nsWindow) = window.ns_window() {
        let nsWindow = nsWindow as usize;
        let _ = window.run_on_main_thread(move || unsafe {
            setTextInput(nsWindow as *mut std::ffi::c_void, active)
        });
    }
}

#[tauri::command]
fn set_hit_rects(rects: Vec<[f64; 4]>) {
    *hitRects.lock().unwrap() = rects;
}

#[tauri::command]
fn set_mouse_capture(active: bool) {
    mouseCapture.store(active, Ordering::Relaxed);
}

#[tauri::command]
fn set_pointer(app_handle: tauri::AppHandle, cursor: String) -> Result<(), String> {
    let mode = match cursor.as_str() {
        "pointer" => 1,
        "resize" => 2,
        "not-allowed" => 3,
        _ => 0,
    };
    if pointerMode.swap(mode, Ordering::Relaxed) == mode {
        return Ok(());
    }

    #[cfg(target_os = "macos")]
    app_handle
        .run_on_main_thread(move || unsafe { setPointerCursor(mode) })
        .map_err(|error| error.to_string())?;

    Ok(())
}

fn httpRequest(port: u16, method: &str, path: &str, body: &str) -> Result<(u16, String), String> {
    let address = SocketAddr::from(([127, 0, 0, 1], port));
    let mut stream =
        TcpStream::connect_timeout(&address, Duration::from_millis(300)).map_err(|error| error.to_string())?;
    let _ = stream.set_read_timeout(Some(Duration::from_secs(3)));
    let _ = stream.set_write_timeout(Some(Duration::from_secs(3)));
    let request = format!(
        "{method} /{path} HTTP/1.1\r\nHost: 127.0.0.1:{port}\r\nContent-Type: application/json\r\nContent-Length: {}\r\nConnection: close\r\n\r\n{body}",
        body.len()
    );
    stream.write_all(request.as_bytes()).map_err(|error| error.to_string())?;
    let mut raw = Vec::new();
    stream.read_to_end(&mut raw).map_err(|error| error.to_string())?;
    let text = String::from_utf8_lossy(&raw);
    let (head, content) = text.split_once("\r\n\r\n").ok_or("bad response")?;
    let status = head
        .lines()
        .next()
        .and_then(|line| line.split_whitespace().nth(1))
        .and_then(|code| code.parse::<u16>().ok())
        .ok_or("bad status")?;
    Ok((status, content.to_string()))
}

#[tauri::command]
async fn api_request(port: u16, method: String, path: String, body: Option<String>) -> Result<(u16, String), String> {
    tauri::async_runtime::spawn_blocking(move || httpRequest(port, &method, &path, body.as_deref().unwrap_or("")))
        .await
        .map_err(|error| error.to_string())?
}

fn nextBytes(reader: &mut BufReader<TcpStream>, chunked: bool) -> Option<Vec<u8>> {
    if !chunked {
        let mut buffer = [0u8; 4096];
        return match reader.read(&mut buffer) {
            Ok(0) | Err(_) => None,
            Ok(count) => Some(buffer[..count].to_vec()),
        };
    }
    let mut line = String::new();
    reader.read_line(&mut line).ok()?;
    let size = usize::from_str_radix(line.trim().split(';').next()?, 16).ok()?;
    if size == 0 {
        return None;
    }
    let mut data = vec![0u8; size + 2];
    reader.read_exact(&mut data).ok()?;
    data.truncate(size);
    Some(data)
}

fn streamEvents(handle: &tauri::AppHandle, port: u16, generation: u64) {
    let address = SocketAddr::from(([127, 0, 0, 1], port));
    let Ok(mut stream) = TcpStream::connect_timeout(&address, Duration::from_millis(300)) else {
        return;
    };
    let _ = stream.set_read_timeout(Some(Duration::from_secs(15)));
    let request = format!(
        "GET /events HTTP/1.1\r\nHost: 127.0.0.1:{port}\r\nAccept: text/event-stream\r\nConnection: keep-alive\r\n\r\n"
    );
    if stream.write_all(request.as_bytes()).is_err() {
        return;
    }

    let mut reader = BufReader::new(stream);
    let mut line = String::new();
    if reader.read_line(&mut line).is_err() || !line.contains(" 200") {
        return;
    }
    let mut chunked = false;
    loop {
        line.clear();
        match reader.read_line(&mut line) {
            Ok(0) | Err(_) => return,
            Ok(_) => {}
        }
        let header = line.trim_end().to_ascii_lowercase();
        if header.is_empty() {
            break;
        }
        if header.starts_with("transfer-encoding") && header.contains("chunked") {
            chunked = true;
        }
    }

    let mut pending = String::new();
    while let Some(bytes) = nextBytes(&mut reader, chunked) {
        if watchGeneration.load(Ordering::Relaxed) != generation {
            return;
        }
        pending.push_str(&String::from_utf8_lossy(&bytes));
        while let Some(end) = pending.find("\n\n") {
            let event: String = pending.drain(..end + 2).collect();
            let data = event
                .lines()
                .filter_map(|line| line.strip_prefix("data:"))
                .map(str::trim_start)
                .collect::<Vec<_>>()
                .join("\n");
            if data.is_empty() {
                continue;
            }
            if let Ok(value) = serde_json::from_str::<serde_json::Value>(&data) {
                let _ = handle.emit("seraph-config", value);
            }
        }
    }
}

#[tauri::command]
fn watch_backend(handle: tauri::AppHandle, port: u16) {
    let generation = watchGeneration.fetch_add(1, Ordering::Relaxed) + 1;
    std::thread::spawn(move || {
        streamEvents(&handle, port, generation);
        if watchGeneration.load(Ordering::Relaxed) == generation {
            let _ = handle.emit("seraph-backend-lost", port);
        }
    });
}

#[tauri::command]
fn read_external_config(app_handle: tauri::AppHandle) -> Result<String, String> {
    let path = external_config_path(&app_handle).map_err(|error| error.to_string())?;
    fs::read_to_string(path).map_err(|error| error.to_string())
}

#[tauri::command]
fn external_config_directory(app_handle: tauri::AppHandle) -> Result<String, String> {
    let path = external_config_path(&app_handle).map_err(|error| error.to_string())?;
    let directory = path
        .parent()
        .ok_or_else(|| "config file has no parent directory".to_string())?;
    Ok(directory.to_string_lossy().into_owned())
}

#[tauri::command]
fn request_permissions() -> serde_json::Value {
    #[cfg(target_os = "macos")]
    {
        let status = unsafe { requestPermissions() };
        return serde_json::json!({
            "accessibility": status & 1 != 0,
            "inputMonitoring": status & 2 != 0,
            "eventControl": status & 4 != 0
        });
    }

    #[cfg(not(target_os = "macos"))]
    serde_json::json!({ "supported": false })
}

#[tauri::command]
fn write_external_config(app_handle: tauri::AppHandle, contents: String) -> Result<(), String> {
    let path = external_config_path(&app_handle).map_err(|error| error.to_string())?;
    write_config_file(&path, &contents).map_err(|error| error.to_string())
}

fn write_config_file(path: &std::path::Path, contents: &str) -> std::io::Result<()> {
    if let Some(parent) = path.parent() {
        fs::create_dir_all(parent)?;
    }
    let temporary_path = path.with_extension("jsonc.tmp");
    fs::write(&temporary_path, contents)?;
    fs::rename(temporary_path, path)
}

fn strip_jsonc_comments(contents: &str) -> Result<String, String> {
    let mut chars = contents.chars().peekable();
    let mut output = String::with_capacity(contents.len());
    let mut in_string = false;
    let mut escaped = false;

    while let Some(character) = chars.next() {
        if in_string {
            output.push(character);
            if escaped {
                escaped = false;
            } else if character == '\\' {
                escaped = true;
            } else if character == '"' {
                in_string = false;
            }
            continue;
        }

        if character == '"' {
            in_string = true;
            output.push(character);
        } else if character == '/' && chars.peek() == Some(&'/') {
            chars.next();
            for comment_character in chars.by_ref() {
                if comment_character == '\n' {
                    output.push('\n');
                    break;
                }
            }
        } else if character == '/' && chars.peek() == Some(&'*') {
            chars.next();
            let mut closed = false;
            while let Some(comment_character) = chars.next() {
                if comment_character == '*' && chars.peek() == Some(&'/') {
                    chars.next();
                    closed = true;
                    break;
                }
                if comment_character == '\n' {
                    output.push('\n');
                }
            }
            if !closed {
                return Err("unterminated config comment".into());
            }
        } else {
            output.push(character);
        }
    }

    let mut chars = output.chars().peekable();
    let mut clean = String::with_capacity(output.len());
    let mut in_string = false;
    let mut escaped = false;
    while let Some(character) = chars.next() {
        if in_string {
            clean.push(character);
            if escaped {
                escaped = false;
            } else if character == '\\' {
                escaped = true;
            } else if character == '"' {
                in_string = false;
            }
        } else if character == '"' {
            in_string = true;
            clean.push(character);
        } else if character == ',' {
            let next = chars.clone().find(|character| !character.is_whitespace());
            if next != Some('}') && next != Some(']') {
                clean.push(character);
            }
        } else {
            clean.push(character);
        }
    }

    Ok(clean)
}

#[tauri::command]
fn update_external_config(
    app_handle: tauri::AppHandle,
    group: String,
    field: String,
    value: serde_json::Value,
) -> Result<(), String> {
    if group == "streamer" && field == "enabled" {
        if let Some(window) = app_handle.get_webview_window("main") {
            let _ = window.set_content_protected(value.as_bool().unwrap_or(false));
        }
    }
    let path = external_config_path(&app_handle).map_err(|error| error.to_string())?;
    let contents = fs::read_to_string(&path).map_err(|error| error.to_string())?;
    let updated = update_config_contents(&contents, &group, &field, value)?;
    write_config_file(&path, &updated).map_err(|error| error.to_string())
}

// streamer mode saved in the config: hides the menu from screen recordings
fn streamer_enabled(app_handle: &tauri::AppHandle) -> bool {
    let Ok(path) = external_config_path(app_handle) else { return false };
    let Ok(contents) = fs::read_to_string(path) else { return false };
    let Ok(json) = strip_jsonc_comments(&contents) else { return false };
    serde_json::from_str::<serde_json::Value>(&json)
        .ok()
        .and_then(|config| config.get("streamer")?.get("enabled")?.as_bool())
        .unwrap_or(false)
}

fn update_config_contents(
    contents: &str,
    group: &str,
    field: &str,
    value: serde_json::Value,
) -> Result<String, String> {
    let json = strip_jsonc_comments(contents)?;
    let mut config: serde_json::Value = serde_json::from_str(&json).map_err(|error| error.to_string())?;
    let section = config
        .get_mut(group)
        .and_then(serde_json::Value::as_object_mut)
        .ok_or_else(|| "unknown config group".to_string())?;
    if !section.contains_key(field) {
        const DEFAULT_CONFIG: &str = include_str!("../../../backend/config.jsonc");
        let defaults = strip_jsonc_comments(DEFAULT_CONFIG)?;
        let defaults: serde_json::Value = serde_json::from_str(&defaults).map_err(|error| error.to_string())?;
        if defaults.get(group).and_then(|group| group.get(field)).is_none() {
            return Err("unknown config field".into());
        }
    }
    section.insert(field.to_string(), value);

    serde_json::to_string_pretty(&config).map_err(|error| error.to_string())
}

fn fill_defaults(saved: &mut serde_json::Value, defaults: &serde_json::Value) -> bool {
    let (Some(saved), Some(defaults)) = (saved.as_object_mut(), defaults.as_object()) else {
        return false;
    };
    let mut changed = false;
    for (name, value) in defaults {
        if let Some(current) = saved.get_mut(name) {
            changed |= fill_defaults(current, value);
        } else {
            saved.insert(name.clone(), value.clone());
            changed = true;
        }
    }
    changed
}

fn ensure_external_configs(
    app_handle: &tauri::AppHandle,
) -> Result<(), Box<dyn std::error::Error>> {
    const DEFAULT_CONFIG: &str = include_str!("../../../backend/config.jsonc");

    let config_path = external_config_path(app_handle)?;
    let directory = config_path
        .parent()
        .ok_or("config file has no parent directory")?;

    fs::create_dir_all(&directory)?;

    let default_path = directory.join("defaultConfig.jsonc");

    fs::write(&default_path, DEFAULT_CONFIG)?;
    if !config_path.exists() {
        fs::write(&config_path, DEFAULT_CONFIG)?;
    } else {
        let saved = fs::read_to_string(&config_path)?;
        let saved = strip_jsonc_comments(&saved).map_err(std::io::Error::other)?;
        let mut saved: serde_json::Value = serde_json::from_str(&saved)?;
        let defaults = strip_jsonc_comments(DEFAULT_CONFIG).map_err(std::io::Error::other)?;
        let defaults: serde_json::Value = serde_json::from_str(&defaults)?;
        let mut changed = false;
        if let Some(esp) = saved.get_mut("esp").and_then(serde_json::Value::as_object_mut) {
            if let Some(limit) = esp.remove("distance_limit") {
                esp.entry("distance_limit_max").or_insert(limit);
                changed = true;
            }
        }
        changed |= fill_defaults(&mut saved, &defaults);
        if changed {
            write_config_file(&config_path, &serde_json::to_string_pretty(&saved)?)?;
        }
    }

    Ok(())
}

#[cfg_attr(mobile, tauri::mobile_entry_point)]
pub fn run() {
    tauri::Builder::default()
        .plugin(tauri_plugin_opener::init())
        .invoke_handler(tauri::generate_handler![
            set_hit_rects,
            set_mouse_capture,
            set_pointer,
            set_text_input,
            api_request,
            watch_backend,
            read_external_config,
            external_config_directory,
            request_permissions,
            write_external_config,
            update_external_config
        ])
        .setup(|setupApp| {
            ensure_external_configs(setupApp.handle())?;
            #[cfg(target_os = "macos")]
            if let Err(error) = start_backend() {
                eprintln!("backend launch failed: {error}");
            }
            let window = setupApp.get_webview_window("main").unwrap();
            let _ = window.set_content_protected(streamer_enabled(setupApp.handle()));
            let _ = app.set(setupApp.handle().clone());
            tray::setup(setupApp)?;
            #[cfg(target_os = "macos")]
            {
                setupApp.set_activation_policy(tauri::ActivationPolicy::Accessory);
                if let Ok(nsWindow) = window.ns_window() {
                    unsafe { makeOverlay(nsWindow) };
                }
                unsafe {
                    requestPermissions();
                    setRightShiftCallback(onRightShift);
                    startAltTap(onLeftAlt);
                }
                followRoblox(window.clone());
                watchMouse(window.clone());
            }
            Ok(())
        })
        .build(tauri::generate_context!())
        .expect("error while building tauri application")
        .run(|_, event| {
            #[cfg(target_os = "macos")]
            if matches!(event, tauri::RunEvent::Exit) {
                stop_backend();
            }
        });
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn updates_jsonc_feature_setting() {
        let defaults = include_str!("../../../backend/config.jsonc");
        let updated =
            update_config_contents(defaults, "walkspeed", "enabled", true.into()).unwrap();
        let parsed = serde_json::from_str::<serde_json::Value>(&updated).unwrap();

        assert_eq!(parsed["walkspeed"]["enabled"], true);
    }

    #[test]
    fn writes_config_when_parent_directory_is_missing() {
        let unique = std::time::SystemTime::now()
            .duration_since(std::time::UNIX_EPOCH)
            .unwrap()
            .as_nanos();
        let directory = std::env::temp_dir().join(format!("seraph-config-test-{unique}"));
        let path = directory.join("Seraph/External/Configs/config.jsonc");

        write_config_file(&path, "first").unwrap();
        assert_eq!(fs::read_to_string(&path).unwrap(), "first");
        write_config_file(&path, "second").unwrap();
        assert_eq!(fs::read_to_string(&path).unwrap(), "second");

        fs::remove_dir_all(directory).unwrap();
    }
}
