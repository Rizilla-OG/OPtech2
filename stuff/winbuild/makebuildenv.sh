#!/bin/sh

# ----

CURLVER="8.23.0"
OPENALSOFTVER="1.25.2"
SDL3VER="3.4.20"
VULKANSDKVER="1.4.363.0"
W64DEVKITVER="2.11.0"

# ----

error() {
	if [ -e $WRKDIR ] ; then
		rm -rf $WRKDIR
	fi

	echo "$@" 1>&2
	exit 1
}

usage() {
	echo "Usage: ./$SCRIPTNAME outdir" 1>&2
	exit 2
}

# optech2: a download that fails on HTTP errors, retries, and checks that an
# archive arrived whole (a truncated SDL3 archive broke CI builds twice: tar
# failed, the script went on, and the build died on missing headers)
fetch() {
	out=$1
	url=$2
	tries=0

	while [ $tries -lt 5 ] ; do
		if curl --fail --location --retry 3 --retry-delay 5 --connect-timeout 30 -o "$out" "$url" ; then
			case "$out" in
				*.tar.gz) gzip -t "$out" 2>/dev/null && return 0 ;;
				*.zip) unzip -tq "$out" >/dev/null 2>&1 && return 0 ;;
				*) return 0 ;;
			esac
		fi

		tries=$((tries + 1))
		echo "Download of $url failed or arrived broken, trying again ($tries of 5)" 1>&2
		sleep 10
	done

	return 1
}

# ----

# Out name for error messages.
SCRIPTNAME=$0

# Output directory.
if [ -z $1 ] ; then
	usage
fi
OUTDIR=$1

# Work dir.
WRKDIR=$(mktemp -d)
mkdir -p $WRKDIR/download $WRKDIR/buildenv $WRKDIR/buildenv/dep $WRKDIR/buildenv/home

# --

# w64devkit (32-bit).
fetch $WRKDIR/download/w64devkit-x86.exe https://github.com/skeeto/w64devkit/releases/download/v$W64DEVKITVER/w64devkit-x86-$W64DEVKITVER.7z.exe || error "Couldn't download w64devkit-x86"
$WRKDIR/download/w64devkit-x86.exe -y
mv $WRKDIR/download/w64devkit $WRKDIR/buildenv/w64devkit-x86

# w64devkit (64-bit).
fetch $WRKDIR/download/w64devkit-x64.exe https://github.com/skeeto/w64devkit/releases/download/v$W64DEVKITVER/w64devkit-x64-$W64DEVKITVER.7z.exe || error "Couldn't download w64devkit-x64"
$WRKDIR/download/w64devkit-x64.exe -y
mv $WRKDIR/download/w64devkit $WRKDIR/buildenv/w64devkit-x64

# curl.
fetch $WRKDIR/download/curl.tar.gz https://curl.se/download/curl-$CURLVER.tar.gz || error "Couldn't download curl"
tar -xf $WRKDIR/download/curl.tar.gz -C $WRKDIR/buildenv/dep || error "Couldn't unpack curl"
mv $WRKDIR/buildenv/dep/curl-$CURLVER $WRKDIR/buildenv/dep/curl

# openal-soft.
fetch $WRKDIR/download/openal-soft.zip https://github.com/kcat/openal-soft/releases/download/$OPENALSOFTVER/openal-soft-$OPENALSOFTVER-bin.zip || error "Couldn't download openal-soft"
cd $WRKDIR/buildenv/dep
unzip $WRKDIR/download/openal-soft.zip || error "Couldn't unpack openal-soft"
cd -
mv $WRKDIR/buildenv/dep/openal-soft-$OPENALSOFTVER-bin $WRKDIR/buildenv/dep/openal-soft

# SDL3.
fetch $WRKDIR/download/SDL3.tar.gz https://github.com/libsdl-org/SDL/releases/download/release-$SDL3VER/SDL3-devel-$SDL3VER-mingw.tar.gz || error "Couldn't download SDL3"
tar -xf $WRKDIR/download/SDL3.tar.gz -C $WRKDIR/buildenv/dep || error "Couldn't unpack SDL3"
mv $WRKDIR/buildenv/dep/SDL3-$SDL3VER $WRKDIR/buildenv/dep/SDL3

# Vulkan-SDK.
fetch $WRKDIR/download/vulkan-sdk.tar.gz https://github.com/KhronosGroup/Vulkan-Headers/archive/refs/tags/vulkan-sdk-$VULKANSDKVER.tar.gz || error "Couldn't download Vulkan-SDK"
tar -xf $WRKDIR/download/vulkan-sdk.tar.gz -C $WRKDIR/buildenv/dep || error "Couldn't unpack Vulkan-SDK"
mv $WRKDIR/buildenv/dep/Vulkan-Headers-vulkan-sdk-$VULKANSDKVER $WRKDIR/buildenv/dep/vulkan-sdk

# --

# Set home dir.
echo "home = ..\\home" >> $WRKDIR/buildenv/w64devkit-x86/w64devkit.ini
echo "home = ..\\home" >> $WRKDIR/buildenv/w64devkit-x64/w64devkit.ini

# Create bashrc.
cat > $WRKDIR/buildenv/home/.profile << 'EOL'
export PS1="\w\$ "
export CPATH="$HOME/../dep/curl/include;$HOME/../dep/openal-soft/include;$HOME/../dep/vulkan-sdk/include"
export PKG_CONFIG_PATH="$HOME/../dep/SDL3/$(uname -m)-w64-mingw32/lib/pkgconfig"
EOL

# Create startscripts.
echo "w64devkit-x86\\w64devkit.exe" > $WRKDIR/buildenv/start_x86.bat
echo "w64devkit-x64\\w64devkit.exe" > $WRKDIR/buildenv/start_x64.bat

# --

# Move and cleanup.
mv $WRKDIR/buildenv $OUTDIR
rm -rf $WRKDIR/
