#!/usr/bin/env bash
set -euo pipefail
repo="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
mkdir -p "$repo/local"

clone_locked() {
    local url=$1 revision=$2 destination=$3
    if [[ ! -d "$destination/.git" ]]; then
        git init -q "$destination"
        git -C "$destination" remote add origin "$url"
    fi
    if ! git -C "$destination" cat-file -e "$revision^{commit}" 2>/dev/null; then
        git -C "$destination" fetch --depth 1 origin "$revision"
    fi
    git -C "$destination" switch --detach "$revision"
}

clone_locked https://github.com/FreeRTOS/FreeRTOS-Kernel.git \
    50a23218381574f2ba314109691e1de4f8456684 "$repo/local/freertos-gcc"
clone_locked https://github.com/micro-ROS/micro_ros_setup.git \
    99757720fdf33031a41288d8b69c7c0356f2db64 "$repo/local/micro_ros_setup"

if ! command -v cmake >/dev/null || ! command -v ninja >/dev/null; then
    python3 -m pip install --target "$repo/local/python-tools" cmake==3.31.6 ninja==1.11.1.4
fi
arm-none-eabi-gcc --version | sed -n '1p'
