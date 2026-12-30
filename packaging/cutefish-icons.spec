%global icons_rev e8cd78d458b1405aa50afa1074c360eed7d7faf5
Name: cutefish-icons
Version: 1.0
Release: 0.1.git.e8cd78d%{?dist}
Summary: Cutefish icon theme
License: GPL-3.0-or-later
URL: https://github.com/cutefishos/icons
Source0: %{url}/archive/%{icons_rev}.tar.gz#/icons-%{icons_rev}.tar.gz
BuildArch: noarch
BuildRequires: cmake
%description
The Cutefish desktop icon theme.
%prep
%autosetup -n icons-%{icons_rev}
%build
cmake -S . -B build -DCMAKE_INSTALL_PREFIX=%{_prefix}
cmake --build build
%install
DESTDIR=%{buildroot} cmake --install build
%files
%license LICENSE
%{_datadir}/icons/Cutefish*
