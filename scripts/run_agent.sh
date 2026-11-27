#!/usr/bin/env bash
set -euo pipefail
if (( $# < 1 || $# > 2 )); then
    printf '%s\n' 'Usage: run_agent.sh /dev/serial/by-id/DEVICE [baud]' >&2
    exit 2
fi
device=$1
baud=${2:-230400}
[[ "$baud" =~ ^[1-9][0-9]*$ ]] || { printf '%s\n' 'Use a positive decimal baud rate.' >&2; exit 2; }
[[ -c "$device" ]] || { printf 'Serial device unavailable: %s\n' "$device" >&2; exit 2; }
if command -v ros2 >/dev/null && ros2 pkg prefix micro_ros_agent >/dev/null 2>&1; then
    exec ros2 run micro_ros_agent micro_ros_agent serial --dev "$device" -b "$baud"
fi
case "$baud" in
    50|75|110|134|150|200|300|600|1200|1800|2400|4800|9600|19200|38400|57600|115200|230400|460800|500000|576000|921600|1000000|1152000|1500000|2000000|2500000|3000000|3500000|4000000) ;;
    *) printf 'Pinned serial Agent does not support %s baud.\n' "$baud" >&2; exit 2 ;;
esac
image='microros/micro-ros-agent@sha256:7f5e7e0fd48b04acaec6b1b8ee5187775aac2763da0b2eb5a62aac62d78408cc'
exec docker run --rm --network host --ipc host -e ROS_DOMAIN_ID="${ROS_DOMAIN_ID:-0}" \
    --device "$(realpath -- "$device"):/dev/stm32-rs485" "$image" \
    serial --dev /dev/stm32-rs485 -b "$baud"
