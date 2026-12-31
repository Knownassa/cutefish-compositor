Name:           cutefish-compositor
Version:        1.0
Release:        0.2.checkout%{?dist}
Summary:        Cutefish Wayland compositor and shell
Requires:       cutefish-icons
Requires:       hicolor-icon-theme
Requires:       shared-mime-info
Requires:       fontconfig
License:        BSD-3-Clause AND APSL-2.0 AND Unicode-3.0
URL:            https://github.com/Knownassa/cutefish-compositor
Source0:        cutefish-compositor-checkout.tar.gz
Source1:        cutefish.desktop

BuildRequires:  cmake
BuildRequires:  cmake-rpm-macros
BuildRequires:  gcc-c++
BuildRequires:  gettext
BuildRequires:  cutefish-toolkit-devel
BuildRequires:  cutefish-framework-clients-devel
BuildRequires:  pam-devel
BuildRequires:  pkgconfig(wayland-server) >= 1.23
BuildRequires:  pkgconfig(wayland-client)
BuildRequires:  pkgconfig(wayland-protocols) >= 1.39
BuildRequires:  pkgconfig(harfbuzz)
BuildRequires:  pkgconfig(freetype2)
BuildRequires:  pkgconfig(fontconfig)
BuildRequires:  pkgconfig(icu-uc)
BuildRequires:  pkgconfig(icu-i18n)
BuildRequires:  pkgconfig(libseat)
BuildRequires:  pkgconfig(libdrm)
BuildRequires:  pkgconfig(gbm)
BuildRequires:  pkgconfig(egl)
BuildRequires:  pkgconfig(glesv2)
BuildRequires:  pkgconfig(xkbcommon)
BuildRequires:  pkgconfig(libinput)
BuildRequires:  pkgconfig(libudev)
BuildRequires:  pkgconfig(xcb)
BuildRequires:  pkgconfig(xcb-composite)
BuildRequires:  pkgconfig(xcb-xfixes)
BuildRequires:  pkgconfig(xcb-shape)
BuildRequires:  pkgconfig(xcb-sync)
BuildRequires:  pkgconfig(xcb-render)

%description
A Wayland compositor, window manager and desktop shell for Cutefish.

%package -n cutefish-desktop
Summary:        Cutefish desktop session
Requires:       %{name}%{?_isa} = %{version}-%{release}
Requires:       xorg-x11-server-Xwayland
Requires:       adwaita-icon-theme
Requires:       xdg-desktop-portal
Requires:       xdg-desktop-portal-gtk
Requires:       dbus-tools
Recommends:     NetworkManager
Recommends:     bluez
Recommends:     upower
Recommends:     accountsservice

%description -n cutefish-desktop
Installs the Cutefish compositor and its Wayland session entry.

%prep
%autosetup -n cutefish-compositor-checkout

%build
%cmake -DBUILD_TESTING=OFF -DCMAKE_BUILD_TYPE=Release \
    -DCUTEFISH_PAM_CONFIG="$PWD/data/cutefish-auth-fedora" \
    -DCUTEFISH_PAM_FINGERPRINT_CONFIG="$PWD/data/cutefish-auth-fingerprint-fedora" %{?cutefish_local_flags}
%cmake_build

%install
%cmake_install
install -Dm644 packaging/cutefish-session.desktop "%{buildroot}%{_datadir}/wayland-sessions/cutefish.desktop"
install -Dm755 packaging/cutefish-session "%{buildroot}%{_bindir}/cutefish-session"
install -Dm644 packaging/cutefish-portals.conf "%{buildroot}%{_datadir}/xdg-desktop-portal/cutefish-portals.conf"

%find_lang cutefish-compositor

%files -f cutefish-compositor.lang
%license LICENSE LICENSE.chromium LICENSE.sommelier LICENSE.apsl data/shell/emoji/LICENSE-UNICODE.txt
%{_bindir}/cutefish-compositor
%{_bindir}/cutefish-displayctl
%{_bindir}/cutefish-screenshot
%{_libexecdir}/cutefish-auth-helper
%config(noreplace) %{_sysconfdir}/pam.d/cutefish-auth
%config(noreplace) %{_sysconfdir}/pam.d/cutefish-auth-fingerprint
%{_datadir}/cutefish-compositor/
%{_datadir}/licenses/cutefish-compositor/*.xml
%{_datadir}/applications/cutefish-overview.desktop
%{_datadir}/applications/cutefish-screenshot.desktop
%files -n cutefish-desktop
%{_datadir}/wayland-sessions/cutefish.desktop
%{_bindir}/cutefish-session
%{_datadir}/xdg-desktop-portal/cutefish-portals.conf
