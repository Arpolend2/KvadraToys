Name:       ru.arpolend.KvadraToys
Summary:    KvadraToys tablet keyboard utilities
Version:    1.0.1
Release:    1
License:    WTFPL
Source0:    %{name}-%{version}.tar.bz2

BuildRequires: cmake
BuildRequires: pkgconfig(auroraapp)
BuildRequires: pkgconfig(Qt5Quick)
BuildRequires: pkgconfig(Qt5DBus)
BuildRequires: pkgconfig(Qt5Sensors)
BuildRequires: pkgconfig(Qt5Network)
BuildRequires: pkgconfig(streamcamera)

Requires: nemo-qml-plugin-thumbnailer-qt5

%description
Temporarily disables the Kvadra K001 keyboard and touchpad while the app runs.

%prep
%autosetup

%build
%cmake
%make_build

%install
%make_install

%files
%{_bindir}/%{name}
%{_datadir}/%{name}/qml
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/scalable/apps/%{name}.svg
%{_datadir}/icons/hicolor/86x86/apps/%{name}.png
%{_datadir}/icons/hicolor/108x108/apps/%{name}.png
%{_datadir}/icons/hicolor/128x128/apps/%{name}.png
%{_datadir}/icons/hicolor/172x172/apps/%{name}.png
