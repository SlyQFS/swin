use std::{env, path::PathBuf, process::Command};
fn main() {
    println!("cargo:rerun-if-changed=src/glass.cpp");
    println!("cargo:rerun-if-changed=src/settings.h");
    let obj = PathBuf::from(env::var_os("OUT_DIR").unwrap()).join("qt.o");
    let flags = Command::new("pkg-config")
        .args(["--cflags", "Qt6Quick", "Qt6QuickWidgets", "KF6WindowSystem"])
        .output()
        .unwrap();
    assert!(
        flags.status.success(),
        "Install Qt6Quick and KF6WindowSystem headers"
    );
    assert!(
        Command::new("c++")
            .args([
                "-std=c++20",
                "-O2",
                "-fPIC",
                "-fvisibility=hidden",
                "-c",
                "src/glass.cpp",
                "-o"
            ])
            .arg(&obj)
            .args(String::from_utf8(flags.stdout).unwrap().split_whitespace())
            .status()
            .unwrap()
            .success()
    );
    println!("cargo:rustc-cdylib-link-arg={}", obj.display());
    for lib in [
        "KF6WindowSystem",
        "Qt6QuickWidgets",
        "Qt6Widgets",
        "Qt6Quick",
        "Qt6Qml",
        "Qt6Gui",
        "Qt6Core",
        "stdc++",
    ] {
        println!("cargo:rustc-cdylib-link-arg=-l{lib}");
    }
}
