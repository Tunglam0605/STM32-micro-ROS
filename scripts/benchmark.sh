#!/usr/bin/env bash
set -euo pipefail
repo="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
image='osrf/ros@sha256:592f97da6b871a438fdb97f86b422ab9f80657e80efa7b98d258894738c8a0c0'
mkdir -p "$repo/results" "$repo/local/benchmark-work"
exec docker run --rm --network host --ipc host --user "$(id -u):$(id -g)" \
    -e HOME=/tmp -e ROS_DOMAIN_ID="${ROS_DOMAIN_ID:-0}" \
    -v "$repo/ros2_ws/src:/src:ro" -v "$repo/results:/results" \
    -v "$repo/local/benchmark-work:/work" -w /work "$image" \
    bash -c 'set -e; source /opt/ros/humble/setup.bash; colcon build --base-paths /src; source install/setup.bash; cd /results; exec ros2 run stm32_benchmark echo_benchmark "$@"' benchmark "$@"
