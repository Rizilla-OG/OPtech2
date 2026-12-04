#!/bin/sh
# optech2: rebuilds FSR 2's Vulkan shader headers (src/client/refresh/vk/fsr2/generated/)
# with AMD's FidelityFX_SC.exe under Wine, as AMD's own CMake does on Windows.
# Only needed when the FSR 2 shaders change; the headers are committed.
#
#   tools/gen_fsr2_shaders.sh <FidelityFX-FSR2 checkout (v2.2.1)>
#
# Runs Wine headless in a throwaway prefix (your ~/.wine is untouched).
set -e
FSR2_REPO=$(cd "$1" && pwd)
ENGINE=$(cd "$(dirname "$0")/.." && pwd)
OUTPUT="$ENGINE/src/client/refresh/vk/fsr2/generated"
SHADER_TOOL="$FSR2_REPO/tools/sc/FidelityFX_SC.exe"
SHADERS="$ENGINE/src/client/refresh/vk/fsr2/shaders"
WINE_PREFIX=$(mktemp -d)
trap 'rm -rf -- "$WINE_PREFIX"' EXIT

run_wine() {
	env -u DISPLAY -u WAYLAND_DISPLAY WINEPREFIX="$WINE_PREFIX" WINEDEBUG=-all \
		WINEDLLOVERRIDES="winemenubuilder.exe=d;mshtml=;mscoree=" "$@"
}

run_wine wineboot -i
mkdir -p "$OUTPUT"
cd "$SHADERS"

for pass in tcr_autogen autogen_reactive accumulate compute_luminance_pyramid depth_clip lock \
	reconstruct_previous_depth rcas; do
	half='-DFFX_HALF={0,1}'
	# AMD's CMake leaves out 16-bit for this pass
	[ "$pass" = compute_luminance_pyramid ] && half='-DFFX_HALF=0'
	run_wine wine "$SHADER_TOOL" -reflection -deps=gcc -DFFX_GPU=1 \
		-DFFX_FSR2_OPTION_UPSAMPLE_SAMPLERS_USE_DATA_HALF=0 \
		-DFFX_FSR2_OPTION_ACCUMULATE_SAMPLERS_USE_DATA_HALF=0 \
		-DFFX_FSR2_OPTION_REPROJECT_SAMPLERS_USE_DATA_HALF=1 \
		-DFFX_FSR2_OPTION_POSTPROCESSLOCKSTATUS_SAMPLERS_USE_DATA_HALF=0 \
		-DFFX_FSR2_OPTION_UPSAMPLE_USE_LANCZOS_TYPE=2 \
		-compiler=glslang -e main --target-env vulkan1.1 -S comp -Os -DFFX_GLSL=1 \
		'-DFFX_FSR2_OPTION_REPROJECT_USE_LANCZOS_TYPE={0,1}' \
		'-DFFX_FSR2_OPTION_HDR_COLOR_INPUT={0,1}' \
		'-DFFX_FSR2_OPTION_LOW_RESOLUTION_MOTION_VECTORS={0,1}' \
		'-DFFX_FSR2_OPTION_JITTERED_MOTION_VECTORS={0,1}' \
		'-DFFX_FSR2_OPTION_INVERTED_DEPTH={0,1}' \
		'-DFFX_FSR2_OPTION_APPLY_SHARPENING={0,1}' \
		"$half" -name="ffx_fsr2_${pass}_pass" -I. -output="Z:$OUTPUT" "ffx_fsr2_${pass}_pass.glsl"
done

rm -f -- "$OUTPUT"/*.h.d
echo "FSR 2 shader headers written to $OUTPUT"
