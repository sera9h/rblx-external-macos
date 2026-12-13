// @limnixz
fn main() {
    #[cfg(target_os = "macos")]
    {
        cc::Build::new()
            .file("src/rbx_window.m")
            .flag("-fobjc-arc")
            .flag("-mmacosx-version-min=11.0")
            .compile("rbx_window");
        println!("cargo:rustc-link-lib=framework=Cocoa");
        println!("cargo:rustc-link-lib=framework=CoreGraphics");
        println!("cargo:rustc-link-lib=framework=ApplicationServices");
        println!("cargo:rustc-link-lib=framework=WebKit");
        println!("cargo:rerun-if-changed=src/rbx_window.m");
    }
    tauri_build::build()
}
