use std::{env, fs, path::PathBuf};

#[derive(Debug, PartialEq)]
pub struct Settings {
    pub smooth: bool,
    pub rate: Option<f64>,
    pub dolphin_rate: Option<Option<f64>>,
    pub dolphin_speed: u16,
    pub settings_glass: bool,
    pub settings_opacity: u16,
    pub scroll: bool,
    pub duration: u16,
    pub monitor_smooth: bool,
    pub monitor_glass: bool,
    pub monitor_duration: u16,
    pub monitor_step: Option<u16>,
    pub opacity: u16,
    pub table_glass: bool,
}

impl Default for Settings {
    fn default() -> Self {
        Self {
            smooth: true,
            rate: None,
            dolphin_rate: None,
            dolphin_speed: 100,
            settings_glass: false,
            settings_opacity: 80,
            scroll: true,
            duration: 120,
            monitor_smooth: true,
            monitor_glass: true,
            monitor_duration: 150,
            monitor_step: None,
            opacity: 90,
            table_glass: true,
        }
    }
}

impl Settings {
    fn set(&mut self, key: &str, value: &str) {
        match (key, value) {
            ("smooth", "0" | "1") => self.smooth = value == "1",
            ("scroll", "0" | "1") => self.scroll = value == "1",
            ("rate", "auto") => self.rate = None,
            ("dolphin_rate", "inherit") => self.dolphin_rate = None,
            ("dolphin_rate", "auto") => self.dolphin_rate = Some(None),
            ("dolphin_rate", value) => {
                if let Ok(hz @ 24..=500) = value.parse::<u16>() {
                    self.dolphin_rate = Some(Some(f64::from(hz)));
                }
            }
            ("dolphin_speed", value) => {
                if let Ok(speed @ 50..=200) = value.parse() {
                    self.dolphin_speed = speed;
                }
            }
            ("settings_glass", "0" | "1") => self.settings_glass = value == "1",
            ("settings_opacity", "off") => self.settings_glass = false,
            ("settings_opacity", value) => {
                if let Ok(pct @ 65..=100) = value.parse() {
                    self.settings_opacity = pct;
                }
            }
            ("rate", value) => {
                if let Ok(hz) = value.parse::<f64>() {
                    if crate::rate::valid(hz) {
                        self.rate = Some(hz);
                    }
                }
            }
            ("monitor", "both" | "low" | "glass" | "stock") => {
                self.monitor_smooth = matches!(value, "both" | "low");
                self.monitor_glass = matches!(value, "both" | "glass");
            }
            ("monitor_smooth", "0" | "1") => self.monitor_smooth = value == "1",
            ("monitor_glass", "0" | "1") => self.monitor_glass = value == "1",
            ("table_background", "glass" | "native") => self.table_glass = value == "glass",
            ("monitor_step", "auto") => self.monitor_step = None,
            ("monitor_step", value) => {
                if let Ok(px @ 15..=150) = value.parse() {
                    self.monitor_step = Some(px);
                }
            }
            ("monitor_duration", "off") => self.monitor_duration = 0,
            ("monitor_duration", value) => {
                if let Ok(ms @ 85..=160) = value.parse() {
                    self.monitor_duration = ms;
                }
            }
            ("duration", value) => {
                if let Ok(ms @ 85..=160) = value.parse() {
                    self.duration = ms;
                }
            }
            ("opacity", value) => {
                if let Ok(pct @ 65..=100) = value.parse() {
                    self.opacity = pct;
                }
            }
            _ => {}
        }
    }

    fn parse(text: &str) -> Self {
        let mut settings = Self::default();
        for line in text.lines() {
            if let Some((key, value)) = line.split_once('=') {
                settings.set(key.trim(), value.trim());
            }
        }
        settings
    }

    pub fn load() -> Self {
        let base = env::var_os("XDG_CONFIG_HOME")
            .map(PathBuf::from)
            .filter(|p| p.is_absolute())
            .or_else(|| env::var_os("HOME").map(|p| PathBuf::from(p).join(".config")));
        let mut settings = base
            .map(|dir| dir.join("swin/settings.conf"))
            .filter(|p| {
                p.symlink_metadata()
                    .is_ok_and(|m| m.is_file() && m.len() <= 4096)
            })
            .and_then(|path| fs::read_to_string(path).ok())
            .map(|text| Self::parse(&text))
            .unwrap_or_default();
        for (key, var) in [
            ("smooth", "SLY_SMOOTH"),
            ("rate", "SLY_RATE"),
            ("dolphin_rate", "SLY_DOLPHIN_RATE"),
            ("dolphin_speed", "SLY_DOLPHIN_SPEED"),
            ("settings_glass", "SLY_SETTINGS_GLASS"),
            ("settings_opacity", "SLY_SETTINGS_OPACITY"),
            ("scroll", "SLY_SCROLL"),
            ("duration", "SLY_DURATION"),
            ("monitor", "SLY_QUICK_MODE"),
            ("monitor_smooth", "SLY_MONITOR_SMOOTH"),
            ("monitor_glass", "SLY_MONITOR_GLASS"),
            ("monitor_duration", "SLY_DURATION"),
            ("monitor_step", "SLY_MONITOR_STEP"),
            ("table_background", "SLY_TABLE_BACKGROUND"),
            ("opacity", "SLY_OPACITY"),
        ] {
            if let Ok(value) = env::var(var) {
                settings.set(key, &value);
            }
        }
        settings
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn settings_and_overrides() {
        let mut cfg = Settings::parse(
            "smooth=0\nrate=144\nscroll=0\nduration=105\nmonitor=glass\nopacity=76\n",
        );
        assert!(!cfg.smooth && !cfg.scroll);
        assert_eq!(cfg.rate, Some(144.0));
        assert_eq!(cfg.duration, 105);
        assert!(!cfg.monitor_smooth && cfg.monitor_glass);
        assert_eq!(cfg.monitor_duration, 150);
        assert_eq!(cfg.monitor_step, None);
        assert!(cfg.table_glass);
        cfg.set("monitor_step", "40");
        cfg.set("monitor_step", "151");
        assert_eq!(cfg.monitor_step, Some(40));
        cfg.set("monitor_step", "auto");
        assert_eq!(cfg.monitor_step, None);
        cfg.set("table_background", "native");
        assert!(!cfg.table_glass);
        cfg.set("monitor_duration", "off");
        assert_eq!(cfg.monitor_duration, 0);
        cfg.set("monitor_duration", "140");
        assert_eq!(cfg.monitor_duration, 140);
        assert_eq!(cfg.opacity, 76);
        cfg.set("monitor", "stock");
        cfg.set("rate", "auto");
        assert!(!cfg.monitor_smooth && !cfg.monitor_glass);
        assert_eq!(cfg.rate, None);
    }

    #[test]
    fn app_specific_values_do_not_modify_the_global_rate() {
        let mut cfg = Settings::parse(
            "rate=100\ndolphin_rate=144\ndolphin_speed=125\nsettings_glass=1\nsettings_opacity=78\n",
        );
        assert_eq!(cfg.rate, Some(100.));
        assert_eq!(cfg.dolphin_rate, Some(Some(144.)));
        assert_eq!(cfg.dolphin_speed, 125);
        assert!(cfg.settings_glass);
        assert_eq!(cfg.settings_opacity, 78);
        cfg.set("dolphin_rate", "auto");
        assert_eq!(cfg.dolphin_rate, Some(None));
        cfg.set("dolphin_rate", "inherit");
        assert_eq!(cfg.dolphin_rate, None);
        cfg.set("settings_opacity", "off");
        assert!(!cfg.settings_glass);
        assert_eq!(cfg.settings_opacity, 78);
    }

    #[test]
    fn glass_switches_do_not_change_scrolling_or_opacity() {
        let cfg = Settings::parse(
            "monitor=both\nmonitor_glass=0\nopacity=73\nsettings_glass=1\nsettings_opacity=85\n",
        );
        assert!(!cfg.monitor_glass && cfg.monitor_smooth && cfg.settings_glass && cfg.scroll);
        assert_eq!((cfg.opacity, cfg.settings_opacity), (73, 85));
        let cfg = Settings::parse("monitor=stock\nmonitor_glass=1\nsettings_glass=0\n");
        assert!(cfg.monitor_glass && !cfg.monitor_smooth && !cfg.settings_glass);
    }

    #[test]
    fn invalid_options_do_not_break_startup() {
        let bad = "smooth=yes\nscroll=2\nrate=NaN\nduration=161\nopacity=64\nmonitor=x\nPATH=/tmp";
        assert_eq!(Settings::parse(bad), Settings::default());
    }
}
