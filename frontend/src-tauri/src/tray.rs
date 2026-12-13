// @limnixz
use std::sync::atomic::{AtomicBool, Ordering};
use tauri::{
    AppHandle, Emitter, Wry,
    image::Image,
    menu::{CheckMenuItem, IsMenuItem, Menu, MenuEvent, MenuItem, MenuItemKind, PredefinedMenuItem},
    tray::TrayIconBuilder,
};


pub static overlayHidden: AtomicBool = AtomicBool::new(false);

enum Entry {
    Action(&'static str, &'static str),
    Check(&'static str, &'static str, bool),
    Separator,
}

use Entry::{Action, Check, Separator};

const MENU: &[Entry] = &[
    Check("overlay", "Show Seraph", true),
    Action("instance", "New Instance"),
    Separator,
    Action("quit", "Quit Seraph"),
];

fn handle(app: &AppHandle, menu: &Menu<Wry>, id: &str) {
    match id {
        "overlay" => {
            if let Some(MenuItemKind::Check(item)) = menu.get(id) {
                overlayHidden.store(!item.is_checked().unwrap_or(true), Ordering::Relaxed);
            }
        }
        "quit" => app.exit(0),
        other => {
            let _ = app.emit("seraph-tray", other);
        }
    }
}

pub fn setup(app: &tauri::App) -> tauri::Result<()> {
    let handle = app.handle();
    let menu = Menu::new(handle)?;

    for entry in MENU {
        let item: Box<dyn IsMenuItem<Wry>> = match entry {
            Action(id, label) => Box::new(MenuItem::with_id(handle, *id, *label, true, None::<&str>)?),
            Check(id, label, checked) => {
                Box::new(CheckMenuItem::with_id(handle, *id, *label, true, *checked, None::<&str>)?)
            }
            Separator => Box::new(PredefinedMenuItem::separator(handle)?),
        };
        menu.append(item.as_ref())?;
    }

    let events = menu.clone();
    let tray = TrayIconBuilder::with_id("seraph")
        .tooltip("Seraph")
        .menu(&menu)
        .icon_templated(Image::from_bytes(include_bytes!("../../src/assets/media/tray-icon.png"))?)
        .on_menu_event(move |app: &AppHandle, event: MenuEvent| handle_event(app, &events, event));

    tray.build(handle)?;
    Ok(())
}

fn handle_event(app: &AppHandle, menu: &Menu<Wry>, event: MenuEvent) {
    handle(app, menu, event.id().as_ref());
}
