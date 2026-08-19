#!/usr/bin/env bash
set -eo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
workspace_root="${repo_root}/ros2_ws"
native_build="${repo_root}/build-ros2-preflight"
run_dir="${workspace_root}/validation/$(date +%Y%m%d-%H%M%S)"
mkdir -p "${run_dir}"

source /opt/ros/jazzy/setup.bash
source "${workspace_root}/install/setup.bash"
set -u

pids=()
cleanup() {
    for pid in "${pids[@]:-}"; do
        kill -TERM "${pid}" 2>/dev/null || true
    done
    wait 2>/dev/null || true
}
trap cleanup EXIT

"${native_build}/telemetry_server/telemetry_server" 9100 9200 \
    >"${run_dir}/server.log" 2>&1 &
pids+=("$!")
sleep 1

for robot_id in 1 2 3; do
    "${native_build}/robot_simulator" 127.0.0.1 9100 "${robot_id}" \
        >"${run_dir}/robot-${robot_id}.log" 2>&1 &
    pids+=("$!")
done

ros2 launch telemetry_ros2_gateway telemetry_gateway.launch.py \
    server_host:=127.0.0.1 server_port:=9200 \
    >"${run_dir}/gateway.log" 2>&1 &
pids+=("$!")
sleep 4

timeout -k 2s 10s ros2 topic echo /robot/telemetry \
    robot_telemetry_interfaces/msg/RobotTelemetry \
    --qos-reliability best_effort \
    >"${run_dir}/telemetry-live.log" 2>&1 || true
timeout -k 2s 10s stdbuf -oL ros2 topic echo /robot/online_status \
    robot_telemetry_interfaces/msg/RobotOnlineStatus \
    --once --qos-durability volatile \
    >"${run_dir}/online-live.log" 2>&1 &
online_echo_pid=$!
sleep 4
kill -TERM "${pids[3]}"
wait "${pids[3]}" 2>/dev/null || true
sleep 1
wait "${online_echo_pid}" 2>/dev/null || true
grep -q '^robot_id: 3$' "${run_dir}/online-live.log"
grep -q '^online: false$' "${run_dir}/online-live.log"

timeout -k 2s 10s stdbuf -oL ros2 topic echo /robot/online_status \
    robot_telemetry_interfaces/msg/RobotOnlineStatus \
    --once --qos-durability volatile \
    >"${run_dir}/online-reconnected.log" 2>&1 &
online_reconnected_echo_pid=$!
sleep 3
"${native_build}/robot_simulator" 127.0.0.1 9100 3 \
    >"${run_dir}/robot-3-reconnected.log" 2>&1 &
pids+=("$!")
wait "${online_reconnected_echo_pid}" 2>/dev/null || true
grep -q '^robot_id: 3$' "${run_dir}/online-reconnected.log"
grep -q '^online: true$' "${run_dir}/online-reconnected.log"
ros2 service call /robot/get_state \
    robot_telemetry_interfaces/srv/GetRobotState "{robot_id: 3}" \
    >"${run_dir}/service.log" 2>&1

bag_path="${run_dir}/telemetry-bag"
ros2 topic info /robot/telemetry -v >"${run_dir}/topic-info.log"
ros2 bag record -o "${bag_path}" --disable-keyboard-controls \
    --topics /robot/telemetry /robot/online_status \
    >"${run_dir}/bag-record.log" 2>&1 &
bag_pid=$!
pids+=("${bag_pid}")
for _ in $(seq 1 20); do
    if grep -q "Subscribed to topic '/robot/telemetry'" \
           "${run_dir}/bag-record.log" && \
       grep -q "Subscribed to topic '/robot/online_status'" \
           "${run_dir}/bag-record.log"; then
        break
    fi
    sleep 1
done
grep -q "Subscribed to topic '/robot/telemetry'" \
    "${run_dir}/bag-record.log"
grep -q "Subscribed to topic '/robot/online_status'" \
    "${run_dir}/bag-record.log"
sleep 4
kill -TERM "${bag_pid}"
wait "${bag_pid}"
ros2 bag info "${bag_path}" >"${run_dir}/bag-info.log"

grep -q '^robot_id: 1$' "${run_dir}/telemetry-live.log"
grep -q '^robot_id: 2$' "${run_dir}/telemetry-live.log"
grep -q '^robot_id: 3$' "${run_dir}/telemetry-live.log"
grep -q 'found=True' "${run_dir}/service.log"
grep -q 'online=True' "${run_dir}/service.log"
grep -Eq 'Topic: /robot/telemetry .* Count: [1-9][0-9]*' \
    "${run_dir}/bag-info.log"
grep -Eq 'Topic: /robot/online_status .* Count: [1-9][0-9]*' \
    "${run_dir}/bag-info.log"
grep -Eq '^Messages:[[:space:]]+[1-9][0-9]*$' "${run_dir}/bag-info.log"

for pid in "${pids[@]}"; do
    kill -TERM "${pid}" 2>/dev/null || true
done
sleep 2
timeout 8 ros2 topic echo /robot/telemetry \
    robot_telemetry_interfaces/msg/RobotTelemetry --once \
    --qos-reliability best_effort \
    >"${run_dir}/telemetry-replay.log" 2>&1 &
replay_echo_pid=$!
timeout 8 ros2 topic echo /robot/online_status \
    robot_telemetry_interfaces/msg/RobotOnlineStatus --once \
    --qos-durability volatile \
    >"${run_dir}/online-replay.log" 2>&1 &
online_replay_echo_pid=$!
sleep 1
ros2 bag play "${bag_path}" >"${run_dir}/bag-play.log" 2>&1
wait "${replay_echo_pid}"
wait "${online_replay_echo_pid}"
grep -q '^robot_id:' "${run_dir}/telemetry-replay.log"
grep -q '^robot_id:' "${run_dir}/online-replay.log"

printf 'VALIDATION_OK\n%s\n' "${run_dir}"
