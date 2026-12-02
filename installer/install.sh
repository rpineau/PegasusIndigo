#!/bin/bash
#
# Usage: ./install.sh [--udev]
#   --udev  also install the udev rule that gives the wheel a stable name
#           (/dev/ttyPegasusIndigo), then reload udev. Uses sudo for that step only.

INSTALL_UDEV=0
for arg in "$@"; do
    case "$arg" in
        --udev) INSTALL_UDEV=1 ;;
        *) echo "Usage: $0 [--udev]"; exit 1 ;;
    esac
done

TheSkyX_Install=~/Library/Application\ Support/Software\ Bisque/TheSkyX\ Professional\ Edition/TheSkyXInstallPath.txt
echo "TheSkyX_Install = $TheSkyX_Install"

if [ ! -f "$TheSkyX_Install" ]; then
    echo TheSkyXInstallPath.txt not found
    TheSkyX_Path=`/usr/bin/find ~/ -maxdepth 3 -name TheSkyX`
    if [ ! -d "$TheSkyX_Path" ]; then
	   echo TheSkyX application was not found.
    	exit 1
	 fi
else
	TheSkyX_Path=$(<"$TheSkyX_Install")
fi

echo "Installing to $TheSkyX_Path"


if [ ! -d "$TheSkyX_Path" ]; then
    echo TheSkyX Install dir not exist
    exit 1
fi

if [ -d "$TheSkyX_Path/Resources/Common/PlugIns64" ]; then
	PLUGINS_DIR="PlugIns64"
elif [ -d "$TheSkyX_Path/Resources/Common/PlugInsARM32" ]; then
	PLUGINS_DIR="PlugInsARM32"
elif [ -d "$TheSkyX_Path/Resources/Common/PlugInsARM64" ]; then
	PLUGINS_DIR="PlugInsARM64"
else
	PLUGINS_DIR="PlugIns"
fi

cp "./filterwheellist PegasusIndigo.txt" "$TheSkyX_Path/Resources/Common/Miscellaneous Files/"
cp "./libPegasusIndigo.so" "$TheSkyX_Path/Resources/Common/$PLUGINS_DIR/FilterWheelPlugIns/"
cp "./PegasusIndigo.ui" "$TheSkyX_Path/Resources/Common/$PLUGINS_DIR/FilterWheelPlugIns/"

app_owner=`/usr/bin/stat -c "%u" "$TheSkyX_Path" | xargs id -n -u`
if [ ! -z "$app_owner" ]; then
	chown $app_owner "$TheSkyX_Path/Resources/Common/Miscellaneous Files/filterwheellist PegasusIndigo.txt"
	chown $app_owner "$TheSkyX_Path/Resources/Common/$PLUGINS_DIR/FilterWheelPlugIns/libPegasusIndigo.so"
	chown $app_owner "$TheSkyX_Path/Resources/Common/$PLUGINS_DIR/FilterWheelPlugIns/PegasusIndigo.ui"
fi
chmod  755 "$TheSkyX_Path/Resources/Common/$PLUGINS_DIR/FilterWheelPlugIns/libPegasusIndigo.so"

if [ "$INSTALL_UDEV" = "1" ]; then
    RULES="99-pegasus-indigo.rules"
    echo "Installing udev rule /etc/udev/rules.d/$RULES"
    sudo install -m 644 "./$RULES" /etc/udev/rules.d/ || exit 1
    sudo udevadm control --reload-rules || exit 1
    sudo udevadm trigger --subsystem-match=tty --action=add || exit 1
    sudo udevadm settle
    ls -l /dev/ttyPegasusIndigo* 2>/dev/null || echo "No Indigo wheel plugged in right now; the link appears when it is."
else
    echo "Tip: run '$0 --udev' to install a udev rule for a stable /dev/ttyPegasusIndigo device name."
fi
