%global debug_package %{nil}
# Disable LTO: GCC LTO crashes with an illegal instruction under QEMU user-mode emulation.
%global _lto_cflags %{nil}

Name:           zxnimage
Version:        %{?pkgversion}%{!?pkgversion:3.00.00}
Release:        1%{?dist}
Summary:        Image tools for ZX Spectrum next formats
License:        GPL-3.0-or-later
URL:            https://github.com/varmfskii/zxnimage
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  gcc
BuildRequires:  make
BuildRequires:  netpbm-devel
Requires:       netpbm

%description
A set of command line tools and C libraries to convert images to and from
ZX Spectrum, TS2068 and ZX Spectrum Next screen formats. It uses PPM, PGM,
PBM and PAM input and output. It uses system netpbm when available and has
a built-in reader as a fallback.

%prep
%setup -q

%build
make -j"$(nproc)" USE_NETPBM=1

%check
make test USE_NETPBM=1

%install
make install PREFIX=/usr LIBDIR=%{_libdir} DESTDIR=%{buildroot} USE_NETPBM=1

%files
%license LICENSE
%doc README.md
%{_bindir}/*
%{_includedir}/retroimage.h
%{_includedir}/zxnimage.h
%{_includedir}/zxntools.h
%{_includedir}/conv.h
%{_libdir}/*.a
%{_libdir}/*.so
%{_libdir}/*.so.*
%{_mandir}/man1/*
%{_mandir}/man3/*
