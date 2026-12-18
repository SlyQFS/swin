mod rate;
mod settings;

use settings::Settings;
use std::{
    env,
    os::unix::process::CommandExt,
    path::{Path, PathBuf},
    process::Command,
};

fn libraries(name: &str, cfg: &Settings) -> &'static [&'static str] {
    match name {
        "systemsettings" => match (cfg.scroll, cfg.settings_glass && cfg.settings_opacity < 100) {
            (true, true) => &["libsly_scroll.so", "libsly_glass.so"],
            (false, true) => &["libsly_glass.so"],
            (true, _) => &["libsly_scroll.so"],
            _ => &[],
        },
        "plasma-systemmonitor" => {
            match (cfg.monitor_smooth, cfg.monitor_glass && cfg.opacity < 100) {
                (true, true) if cfg.monitor_duration > 0 => {
                    &["libsly_smooth.so", "libsly_scroll.so", "libsly_glass.so"]
                }
                (true, false) if cfg.monitor_duration > 0 => {
                    &["libsly_smooth.so", "libsly_scroll.so"]
                }
                (true, true) => &["libsly_smooth.so", "libsly_glass.so"],
                (true, false) => &["libsly_smooth.so"],
                (false, true) => &["libsly_glass.so"],
                (false, false) => &[],
            }
        }
        _ if cfg.smooth => &["libsly_smooth.so"],
        _ => &[],
    }
}

fn configure(cmd: &mut Command, name: &str, dir: &Path, cfg: &Settings) {
    let libs = libraries(name, cfg);
    if libs.is_empty() {
        return;
    }
    let paths: Vec<_> = libs.iter().map(|lib| dir.join(lib)).collect();
    if paths.iter().any(|p| !p.is_file()) {
        eprintln!("swin: missing library in {}, starting stock", dir.display());
        return;
    }
    let Ok(preload) = env::join_paths(paths) else {
        return;
    };
    cmd.env("LD_PRELOAD", preload);
    match name {
        "systemsettings" => {
            cmd.env("SLY_DURATION", cfg.duration.to_string());
            if libs.contains(&"libsly_glass.so") {
                cmd.env("SLY_SETTINGS_OPACITY", cfg.settings_opacity.to_string());
            }
        }
        "dolphin" => {
            let rate = cfg.dolphin_rate.unwrap_or(cfg.rate);
            cmd.env("SLY_RATE", rate.unwrap_or_default().to_string());
            cmd.env("SLY_ANIMATION_SPEED", cfg.dolphin_speed.to_string());
        }
        "plasma-systemmonitor" => {
            if cfg.monitor_smooth {
                cmd.env("QSG_RENDER_LOOP", "basic");
                if cfg.monitor_duration > 0 {
                    cmd.env("SLY_DURATION", cfg.monitor_duration.to_string());
                    if let Some(step) = cfg.monitor_step {
                        cmd.env("SLY_MONITOR_STEP", step.to_string());
                    }
                }
            }
            if libs.contains(&"libsly_glass.so") {
                cmd.env("SLY_OPACITY", cfg.opacity.to_string());
                cmd.env(
                    "SLY_TABLE_BACKGROUND",
                    if cfg.table_glass { "glass" } else { "native" },
                );
            }
        }
        _ => {
            cmd.env("SLY_RATE", cfg.rate.unwrap_or_default().to_string());
        }
    }
}

fn main() -> Result<(), Box<dyn std::error::Error>> {
    let mut args = env::args_os().skip(1).peekable();
    let normal = args.next_if(|x| x == "--launch").is_some();
    let dir = if args.next_if(|x| x == "--lib-dir").is_some() {
        PathBuf::from(args.next().ok_or("Missing library directory")?)
    } else {
        env::current_exe()?
            .parent()
            .ok_or("Missing directory")?
            .to_owned()
    };
    let mut cfg = Settings::load();
    if args.next_if(|x| x == "--hz").is_some() {
        let hz = args.next().ok_or("Missing Hz")?.to_string_lossy().parse()?;
        if !rate::valid(hz) {
            return Err("Expected 24..500 Hz".into());
        }
        cfg.rate = Some(hz);
        cfg.dolphin_rate = None;
        eprintln!("Target {:.3} ms", rate::period(hz, 0.) as f64 / 1e6);
    }
    let app = args.next().unwrap_or_else(|| "dolphin".into());
    let name = app.to_str().ok_or("Invalid application")?;
    match name {
        "--help" | "-h" => {
            println!("sly-smooth [--launch] [--lib-dir DIR] [--hz HZ] APP [args...]");
            return Ok(());
        }
        "dolphin"
        | "kate"
        | "ark"
        | "gwenview"
        | "konsole"
        | "systemsettings"
        | "plasma-systemmonitor" => (),
        _ => return Err("Unsupported application. See --help".into()),
    }
    let mut cmd = Command::new(format!("/usr/bin/{name}"));
    if !normal && name == "dolphin" {
        cmd.arg("--new-window");
    }
    if env::var_os("LD_PRELOAD").is_none_or(|v| v.is_empty())
        && env::var("SLY_DISABLE").as_deref() != Ok("1")
    {
        configure(&mut cmd, name, &dir, &cfg);
    }
    Err(cmd.args(args).exec().into())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn independent_settings_glass_and_dolphin_timing() {
        let mut cfg = Settings {
            rate: Some(100.),
            dolphin_rate: Some(Some(144.)),
            dolphin_speed: 125,
            settings_glass: true,
            ..Default::default()
        };
        assert_eq!(libraries("systemsettings", &cfg).len(), 2);
        cfg.scroll = false;
        assert_eq!(libraries("systemsettings", &cfg), ["libsly_glass.so"]);
        cfg.settings_opacity = 100;
        assert!(libraries("systemsettings", &cfg).is_empty());
        assert_eq!(cfg.dolphin_rate.unwrap_or(cfg.rate), Some(144.));
        assert_eq!(cfg.rate, Some(100.));
    }

    #[test]
    fn application_switches_are_independent() {
        let mut cfg = Settings {
            smooth: false,
            ..Default::default()
        };
        assert!(libraries("kate", &cfg).is_empty());
        assert_eq!(libraries("systemsettings", &cfg), ["libsly_scroll.so"]);
        assert_eq!(libraries("plasma-systemmonitor", &cfg).len(), 3);
        cfg.scroll = false;
        assert!(libraries("systemsettings", &cfg).is_empty());
        assert!(libraries("plasma-systemmonitor", &cfg).contains(&"libsly_scroll.so"));
        cfg.monitor_duration = 0;
        assert_eq!(libraries("plasma-systemmonitor", &cfg).len(), 2);
        for (smooth, glass, files) in [
            (false, true, &["libsly_glass.so"][..]),
            (true, false, &["libsly_smooth.so"][..]),
            (false, false, &[][..]),
        ] {
            cfg.monitor_smooth = smooth;
            cfg.monitor_glass = glass;
            assert_eq!(libraries("plasma-systemmonitor", &cfg), files);
        }
        cfg.monitor_glass = true;
        cfg.opacity = 100;
        assert!(libraries("plasma-systemmonitor", &cfg).is_empty());
    }
}
