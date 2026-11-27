#!/usr/bin/env bash
set -eo pipefail
source /opt/ros/humble/setup.bash
recipe=/research/middleware/micro_ros
export COLCON_DEFAULTS_FILE="$recipe/defaults.yaml"

colcon build --base-paths /micro_ros_setup --merge-install
source install/setup.bash
prefix="$(ros2 pkg prefix micro_ros_setup)"
export FW_TARGETDIR="$PWD/firmware"
mkdir -p "$FW_TARGETDIR"/{dev_ws,mcu_ws}
printf 'generate_lib\ngeneric\n' > "$FW_TARGETDIR/PLATFORM"
touch "$FW_TARGETDIR/COLCON_IGNORE"

for workspace in dev mcu; do
    destination="$FW_TARGETDIR/${workspace}_ws"
    python3 - "$destination" "$recipe/$workspace.repos" <<'PYTHON'
import pathlib
import subprocess
import sys
import yaml

destination = pathlib.Path(sys.argv[1])
with open(sys.argv[2], encoding='utf-8') as manifest:
    expected = yaml.safe_load(manifest)['repositories']

for name, source in expected.items():
    checkout = destination / name
    if not (checkout / '.git').is_dir():
        checkout.mkdir(parents=True, exist_ok=True)
        subprocess.run(['git', 'init', '-q', checkout], check=True)
        subprocess.run(['git', '-C', checkout, 'remote', 'add', 'origin', source['url']],
                       check=True)
    def git(*args, **kwargs):
        return subprocess.run(['git', '-C', checkout, *args], text=True, **kwargs)

    revision = source['version']
    if git('rev-parse', '--verify', 'HEAD', capture_output=True).returncode:
        git('fetch', '--quiet', '--depth=1', 'origin', revision, check=True)
        git('checkout', '-q', '--detach', revision, check=True)
    actual = git('rev-parse', 'HEAD', capture_output=True, check=True).stdout.strip()
    if actual != revision or git('status', '--porcelain', '--untracked-files=no',
                                 capture_output=True, check=True).stdout:
        raise SystemExit(f'Locked package mismatch: {checkout}')
PYTHON
done

# Apply the upstream generate_lib workspace setup to the pinned checkouts.
source "$prefix/config/generate_lib/generic/create.sh"
(
    RTOS=generate_lib
    source "$prefix/lib/micro_ros_setup/clean_env.sh"
    cd "$FW_TARGETDIR/dev_ws"
    colcon build --cmake-clean-cache --cmake-args -DBUILD_TESTING=OFF
)
ros2 run micro_ros_setup build_firmware.sh "$recipe/toolchain.cmake" /micro_ros_colcon.meta
