%global framework_rev 60d51bc5b8f078bdf02e86c9161fa7ba614c00c4

Name:           cutefish-framework-clients
Version:        1.0
Release:        0.1.git60d51bc%{?dist}
Summary:        Cutefish system service clients
License:        BSD-3-Clause
URL:            https://github.com/cutefishos/cutefish-framework
Source0:        %{url}/archive/%{framework_rev}.tar.gz#/cutefish-framework-%{framework_rev}.tar.gz
Source1:        framework-clients-CMakeLists.txt

BuildRequires:  cmake
BuildRequires:  cmake-rpm-macros
BuildRequires:  gcc-c++
BuildRequires:  cutefish-toolkit-devel
BuildRequires:  pkgconfig(libpipewire-0.3) >= 0.3.65
BuildRequires:  pkgconfig(libspa-0.2)

%description
Cutefish clients for accounts, appearance, audio, Bluetooth, networking,
power profiles and power management.

%package devel
Summary:        Development files for Cutefish framework clients
Requires:       %{name}%{?_isa} = %{version}-%{release}
Requires:       cutefish-toolkit-devel

%description devel
Headers and CMake files for Cutefish framework clients.

%prep
%autosetup -n cutefish-framework-%{framework_rev}
mkdir clients-build-entry
cp "%{SOURCE1}" clients-build-entry/CMakeLists.txt

%build
%cmake -S clients-build-entry \
    -DCUTEFISH_FRAMEWORK_SOURCE_DIR="$PWD" \
    -DCUTEFISH_FRAMEWORK_CLIENTS="accounts;appearance;audio;bluez;networkmanager;powerprofiles;upower" \
    -DBUILD_TESTING=OFF -DCMAKE_BUILD_TYPE=Release %{?cutefish_local_flags}
%cmake_build

%install
%cmake_install

%files
%license LICENSE
%{_libdir}/libcutefish-*-client.so.*

%files devel
%{_includedir}/cutefish/
%{_libdir}/libcutefish-*-client.so
%{_libdir}/cmake/CutefishClients/
