#!/usr/bin/env bash
set -euo pipefail
repo="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
image='osrf/ros@sha256:592f97da6b871a438fdb97f86b422ab9f80657e80efa7b98d258894738c8a0c0'
work=${MICRO_ROS_BUILD_WORK:-"$repo/local/uros-work"}
setup="$repo/local/micro_ros_setup"
meta="$(realpath -e "${MICRO_ROS_COLCON_META:-$repo/middleware/micro_ros/colcon.meta}")"
compiler="$(readlink -f "$(command -v arm-none-eabi-gcc)")"
toolchain="$(dirname "$(dirname "$compiler")")"
case "$(arm-none-eabi-gcc -dumpfullversion)" in
    15.3.1) ;;
    *) printf '%s\n' 'The pinned library recipe uses GNU Arm Embedded 15.3.1.' >&2; exit 2 ;;
esac
[[ "$(git -C "$setup" rev-parse HEAD)" == 99757720fdf33031a41288d8b69c7c0356f2db64 ]]
mkdir -p "$work"
work="$(cd -- "$work" && pwd)"
docker run --rm --user "$(id -u):$(id -g)" -e HOME=/tmp -e MAKEFLAGS=-j2 \
    -e PATH=/arm/bin:/opt/ros/humble/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin \
    -v "$toolchain:/arm:ro" -v "$work:/work" -v "$setup:/micro_ros_setup:ro" \
    -v "$repo/middleware:/research/middleware:ro" -v "$repo/cmake:/research/cmake:ro" \
    -v "$meta:/micro_ros_colcon.meta:ro" \
    -w /work "$image" bash /research/middleware/micro_ros/build_in_container.sh
test -s "$work/firmware/build/libmicroros.a"
arm-none-eabi-readelf -A "$work/firmware/build/libmicroros.a" |
    awk '/Tag_ABI_VFP_args: VFP registers/ { hard = 1 } END { exit !hard }'
sha256sum "$work/firmware/build/libmicroros.a"
