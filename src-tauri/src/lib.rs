/// Agent.lol External shell.
///
/// This is intentionally the *entire* backend: build the window and run it.
/// All visuals and interaction live in `src/` (HTML/CSS/JS), rendered by
/// the system WebView2 engine — the same rendering approach as Tauri,
/// without Electron's bundled Chromium. Frontend assets are embedded
/// at build time by `tauri::generate_context!()` below (700×500 window,
/// flat mono UI, watermark strip, JS window dragging).
#[cfg_attr(mobile, tauri::mobile_entry_point)]
pub fn run() {
    tauri::Builder::default()
        .run(tauri::generate_context!())
        .expect("error while running Agent.lol External");
}
