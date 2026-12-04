#!/bin/sh
# optech2: rebuilds the Vulkan shader headers of FSR 3 (the 3.1 upscaler, frame interpolation and optical flow,
# src/client/refresh/vk/fsr3/generated/) with AMD's FidelityFX_SC.exe under Wine, with the arguments of AMD's
# own CMake (FidelityFX SDK v1.1.4). Only needed when those shaders change; the headers are committed.
#
#   tools/gen_fsr3_shaders.sh <FidelityFX-SDK checkout (v1.1.4)>
#   ONLY=rcas tools/gen_fsr3_shaders.sh ...   (just the shaders whose name has "rcas")
#
# Runs Wine headless in a throwaway prefix (your ~/.wine is untouched).
set -e
SDK=$(cd "$1" && pwd)
ENGINE=$(cd "$(dirname "$0")/.." && pwd)
FSR3="$ENGINE/src/client/refresh/vk/fsr3"
OUTPUT="$FSR3/generated"
SHADER_TOOL="$SDK/sdk/tools/binary_store/FidelityFX_SC.exe"
WINE_PREFIX=$(mktemp -d)
trap 'rm -rf -- "$WINE_PREFIX"' EXIT

run_wine() {
	env -u DISPLAY -u WAYLAND_DISPLAY WINEPREFIX="$WINE_PREFIX" WINEDEBUG=-all \
		WINEDLLOVERRIDES="winemenubuilder.exe=d;mshtml=;mscoree=" "$@"
}

# one shader in AMD's four builds: wave32 and wave64 (the same SPIR-V for GLSL), each without and with 16-bit math
compile() {
	effect=$1
	shader=$2
	shift 2
	name=$(basename "$shader" .glsl)
	# ONLY=<part of a shader name>: rebuild just the matching shaders
	case $name in
	*"${ONLY:-}"*) ;;
	*) return 0 ;;
	esac
	for variant in "" _wave64 _16bit _wave64_16bit; do
		case $variant in
		*16bit) half=1 ;;
		*) half=0 ;;
		esac
		run_wine wine "$SHADER_TOOL" "$@" -reflection -deps=gcc -DFFX_GPU=1 \
			-compiler=glslang -e CS --target-env vulkan1.2 -S comp -Os -DFFX_GLSL=1 \
			-name="$name$variant" -DFFX_HALF=$half \
			-Iinclude/FidelityFX/gpu "-Iinclude/FidelityFX/gpu/$effect" \
			-output="Z:$OUTPUT" "$shader"
	done
}

run_wine wineboot -i
mkdir -p "$OUTPUT"
cd "$FSR3"

for shader in src/backends/vk/shaders/frameinterpolation/*.glsl; do
	compile frameinterpolation "$shader" \
		-DFFX_FRAMEINTERPOLATION_OPTION_UPSAMPLE_SAMPLERS_USE_DATA_HALF=0 \
		-DFFX_FRAMEINTERPOLATION_OPTION_ACCUMULATE_SAMPLERS_USE_DATA_HALF=0 \
		-DFFX_FRAMEINTERPOLATION_OPTION_REPROJECT_SAMPLERS_USE_DATA_HALF=1 \
		-DFFX_FRAMEINTERPOLATION_OPTION_POSTPROCESSLOCKSTATUS_SAMPLERS_USE_DATA_HALF=0 \
		-DFFX_FRAMEINTERPOLATION_OPTION_UPSAMPLE_USE_LANCZOS_TYPE=2 \
		'-DFFX_FRAMEINTERPOLATION_OPTION_LOW_RES_MOTION_VECTORS={0,1}' \
		'-DFFX_FRAMEINTERPOLATION_OPTION_JITTER_MOTION_VECTORS={0,1}' \
		'-DFFX_FRAMEINTERPOLATION_OPTION_INVERTED_DEPTH={0,1}'
done

for shader in src/backends/vk/shaders/fsr3upscaler/*.glsl; do
	compile fsr3upscaler "$shader" \
		-DFFX_FSR3UPSCALER_OPTION_UPSAMPLE_SAMPLERS_USE_DATA_HALF=0 \
		-DFFX_FSR3UPSCALER_OPTION_ACCUMULATE_SAMPLERS_USE_DATA_HALF=0 \
		-DFFX_FSR3UPSCALER_OPTION_REPROJECT_SAMPLERS_USE_DATA_HALF=1 \
		-DFFX_FSR3UPSCALER_OPTION_POSTPROCESSLOCKSTATUS_SAMPLERS_USE_DATA_HALF=0 \
		-DFFX_FSR3UPSCALER_OPTION_UPSAMPLE_USE_LANCZOS_TYPE=2 \
		'-DFFX_FSR3UPSCALER_OPTION_REPROJECT_USE_LANCZOS_TYPE={0,1}' \
		'-DFFX_FSR3UPSCALER_OPTION_HDR_COLOR_INPUT={0,1}' \
		'-DFFX_FSR3UPSCALER_OPTION_LOW_RESOLUTION_MOTION_VECTORS={0,1}' \
		'-DFFX_FSR3UPSCALER_OPTION_JITTERED_MOTION_VECTORS={0,1}' \
		'-DFFX_FSR3UPSCALER_OPTION_INVERTED_DEPTH={0,1}' \
		'-DFFX_FSR3UPSCALER_OPTION_APPLY_SHARPENING={0,1}'
done

for shader in src/backends/vk/shaders/opticalflow/*.glsl; do
	compile opticalflow "$shader" '-DFFX_OPTICALFLOW_OPTION_HDR_COLOR_INPUT={0,1}'
done

rm -f -- "$OUTPUT"/*.h.d
echo "FSR 3 shader headers written to $OUTPUT"
