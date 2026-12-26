%global debug_package %{nil}

Name:           swin
Version:        %{swin_version}
Release:        1%{?dist}
Summary:        Per-application Qt animation timing, wheel smoothing and blur for KDE Plasma 6
License:        GPL-3.0-only
URL:            https://github.com/SlyQFS/swin
Source0:        swin-%{version}.tar.gz

BuildRequires:  cargo
BuildRequires:  gcc-c++
BuildRequires:  pkgconfig
BuildRequires:  qt6-qtbase-devel >= 6.8
BuildRequires:  qt6-qtdeclarative-devel
BuildRequires:  kf6-kwindowsystem-devel

Requires:       bash
Requires:       coreutils
Requires:       gawk
Requires:       python3
Requires:       systemd
Requires:       kf6-kservice
Requires:       kf6-kwindowsystem
Requires:       procps-ng

%description
Per-application Qt animation timing, wheel smoothing and blur for KDE Plasma 6.

%prep
%autosetup

%build
for manifest in Cargo.toml glass/Cargo.toml scroll/Cargo.toml; do
    cargo build --locked --release --target-dir "%{_builddir}/target" --manifest-path "$manifest"
done

%install
dest="%{buildroot}/usr/lib/swin"
install -Dm755 -t "$dest" swin desktop \
    "%{_builddir}/target/release/sly-smooth" \
    "%{_builddir}/target/release/libsly_smooth.so" \
    "%{_builddir}/target/release/libsly_scroll.so" \
    "%{_builddir}/target/release/libsly_glass.so"
install -m644 -t "$dest" preferences.py tui.py
install -Dm755 -t "$dest/bench" bench/diagnose bench/gpu-apps bench/mouse bench/resources
install -m644 bench/reports.sh "$dest/bench/"
install -d "%{buildroot}/usr/bin"
ln -s ../lib/swin/swin "%{buildroot}/usr/bin/swin"
install -Dm644 swin.service "%{buildroot}/usr/lib/systemd/user/swin.service"
install -Dm644 README.md "%{buildroot}/usr/share/doc/swin/README.md"
install -Dm644 -t "%{buildroot}/usr/share/doc/swin/docs" docs/swin.svg docs/terminal.svg docs/settings.png

%files
%license LICENSE
/usr/bin/swin
/usr/lib/swin
/usr/lib/systemd/user/swin.service
%doc /usr/share/doc/swin/README.md
%doc /usr/share/doc/swin/docs
