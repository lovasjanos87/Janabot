#!/usr/bin/env bash
set -eo pipefail
cd "$(dirname "$0")/.."
case "${1:-}" in
  pc) paths=(src/common src/pc) ;;
  pi) paths=(src/common src/pi src/bno085_uart src/diffdrive_arduino
      src/imu_9dof_lsm303_l3gd_serial src/janabot_power_control src/ldlidar_ros2_ws
      src/image_common src/image_transport_plugins src/ros2_v4l2_camera src/vision_opencv) ;;
  *) echo "Használat: bash scripts/build.sh pc|pi" >&2; exit 2 ;;
esac
for path in "${paths[@]}"; do
  if [[ ! -d "$path" ]]; then
    echo "Hiányzik: $path. A külső csomagokhoz: vcs import src < dependencies.repos" >&2
    exit 1
  fi
done
if ! find "${paths[@]}" -name package.xml -print -quit | grep -q .; then
  echo "A kiválasztott géphez még nincs ROS 2 csomag."
  exit 0
fi
source /opt/ros/humble/setup.bash
shift
colcon build --base-paths "${paths[@]}" "$@"
