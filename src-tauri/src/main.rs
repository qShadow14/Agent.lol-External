// Prevent a console window from opening next to the UI on Windows (release builds).
#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]

fn main() {
    agent_lol_lib::run();
}
