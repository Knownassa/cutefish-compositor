%global toolkit_rev 6c8e76b97a6916f22db1ad47e849cb8795d8ec56
%global skia_rev 9512aca3e71f1f5b9d8148e3936b43e7213d3c91
%global gn_rev b2afae122eeb6ce09c52d63f67dc53fc517dbdc8

Name:           cutefish-toolkit
Version:        1.0
Release:        0.1.git6c8e76b%{?dist}
Summary:        Cutefish Wayland UI toolkit
License:        BSD-3-Clause
# JPEG XL is loaded dynamically and is not detected by RPM's ELF scanner.
Requires:       libjxl
URL:            https://github.com/cutefishos/cutefish-toolkit
Source0:        %{url}/archive/%{toolkit_rev}.tar.gz#/cutefish-toolkit-%{toolkit_rev}.tar.gz
Source1:        https://github.com/google/skia/archive/%{skia_rev}.tar.gz#/skia-%{skia_rev}.tar.gz
Source2:        https://chrome-infra-packages.appspot.com/dl/gn/gn/linux-amd64/+/git_revision:%{gn_rev}#/gn-linux-amd64.zip
ExclusiveArch:  x86_64

BuildRequires:  cmake
BuildRequires:  cmake-rpm-macros
BuildRequires:  gcc-c++
BuildRequires:  clang
BuildRequires:  ninja-build
BuildRequires:  unzip
BuildRequires:  gettext
BuildRequires:  pkgconfig(wayland-client) >= 1.23
BuildRequires:  pkgconfig(wayland-egl)
BuildRequires:  pkgconfig(wayland-protocols) >= 1.39
BuildRequires:  pkgconfig(egl)
BuildRequires:  pkgconfig(glesv2)
BuildRequires:  pkgconfig(xkbcommon)
BuildRequires:  pkgconfig(libsystemd)
BuildRequires:  pkgconfig(fontconfig)
BuildRequires:  pkgconfig(freetype2)
BuildRequires:  pkgconfig(harfbuzz)
BuildRequires:  pkgconfig(icu-uc)
BuildRequires:  pkgconfig(icu-i18n)
BuildRequires:  pkgconfig(libpng)
BuildRequires:  pkgconfig(libjpeg)
BuildRequires:  pkgconfig(zlib)
BuildRequires:  pkgconfig(expat)
BuildRequires:  pkgconfig(libwebp)
BuildRequires:  pkgconfig(libwebpdemux)
BuildRequires:  pkgconfig(libtiff-4)
BuildRequires:  pkgconfig(libheif)
BuildRequires:  pkgconfig(libjxl)
BuildRequires:  pkgconfig(libjxl_threads)

%description
A Wayland UI toolkit using Skia and OpenGL ES.

%package devel
Summary:        Development files for Cutefish Toolkit
Requires:       %{name}%{?_isa} = %{version}-%{release}

%description devel
Headers and CMake files for Cutefish Toolkit.

%prep
%autosetup -n cutefish-toolkit-%{toolkit_rev}
mkdir -p third_party/skia
tar -xf "%{SOURCE1}" -C third_party/skia --strip-components=1
unzip -q "%{SOURCE2}" -d third_party/skia/bin
chmod +x third_party/skia/bin/gn
cp third_party/skia/LICENSE LICENSE.skia

%build
%cmake -DBUILD_TESTING=OFF -DCMAKE_BUILD_TYPE=Release %{?cutefish_local_flags}
%cmake_build

%install
%cmake_install

%find_lang cutefish-toolkit

%files -f cutefish-toolkit.lang
%license LICENSE LICENSE.skia
%{_libdir}/libcutefish-toolkit*.so.*

%files devel
%{_includedir}/cutefish-toolkit*
%{_libdir}/libcutefish-toolkit*.so
%{_libdir}/cmake/CutefishToolkit/
