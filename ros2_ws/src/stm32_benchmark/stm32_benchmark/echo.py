import argparse
import csv
import math
import secrets
import struct
import time
from pathlib import Path

import rclpy
from rclpy.node import Node
from rclpy.qos import HistoryPolicy, QoSProfile, ReliabilityPolicy
from rclpy.serialization import serialize_message
from std_msgs.msg import UInt8MultiArray

from .statistics import EchoStats


class EchoBenchmark(Node):
    def __init__(self, config):
        super().__init__('stm32_echo_benchmark')
        self.config = config
        self.stats = EchoStats()
        self.sequence = secrets.randbits(32)
        self.padding = bytes(index % 251 for index in range(config.payload - 4))
        reliability = (ReliabilityPolicy.RELIABLE if config.qos == 'reliable'
                       else ReliabilityPolicy.BEST_EFFORT)
        qos = QoSProfile(history=HistoryPolicy.KEEP_LAST, depth=config.depth,
                         reliability=reliability)
        self.publisher = self.create_publisher(UInt8MultiArray, '/stm32/benchmark_in', qos)
        self.subscription = self.create_subscription(
            UInt8MultiArray, '/stm32/benchmark_out', self.on_echo, qos)

    def on_echo(self, msg):
        now = time.monotonic_ns()
        payload = bytes(msg.data)
        if len(payload) != self.config.payload or payload[4:] != self.padding:
            self.stats.corrupted += 1
            return
        self.stats.receive(struct.unpack_from('<I', payload)[0], now)

    def send(self):
        sequence = self.sequence
        msg = UInt8MultiArray(data=struct.pack('<I', sequence) + self.padding)
        self.stats.sent[sequence] = time.monotonic_ns()
        self.publisher.publish(msg)
        self.sequence = (sequence + 1) & 0xFFFFFFFF


def write_results(config, stats, send_ns, observation_ns):
    base = Path(config.output)
    base.parent.mkdir(parents=True, exist_ok=True)
    summary = {
        "qos": config.qos,
        "requested_hz": config.frequency,
        "payload_bytes": config.payload,
        "ros_serialized_bytes": len(serialize_message(UInt8MultiArray(data=bytes(config.payload)))),
        "baud": config.baud,
        "send_duration_s": send_ns / 1e9,
        "observation_duration_s": observation_ns / 1e9,
        **stats.summary(config.payload, send_ns, observation_ns),
    }
    summary_path = base.with_name(base.name + '_summary.csv')
    with summary_path.open('x', newline='') as file:
        writer = csv.DictWriter(file, fieldnames=summary)
        writer.writeheader()
        writer.writerow(summary)
    with base.with_name(base.name + '_samples.csv').open('x', newline='') as file:
        writer = csv.writer(file)
        writer.writerow(('sequence', 'sent_monotonic_ns', 'received_monotonic_ns', 'rtt_us'))
        for sequence, sent in stats.sent.items():
            received = stats.received.get(sequence)
            writer.writerow((sequence, sent, received, (received - sent) / 1000
                             if received is not None else None))
    print(summary)


def main():
    parser = argparse.ArgumentParser(description='Run a hardware ROS 2 echo measurement')
    parser.add_argument('--frequency', type=float, default=100.0)
    parser.add_argument('--payload', type=int, default=4)
    parser.add_argument('--qos', choices=('best-effort', 'reliable'), default='best-effort')
    parser.add_argument('--depth', type=int, default=16)
    parser.add_argument('--duration', type=float, default=10.0)
    parser.add_argument('--drain', type=float, default=1.0)
    parser.add_argument('--discovery-timeout', type=float, default=15.0)
    parser.add_argument('--baud', type=int, default=230400)
    parser.add_argument('--output', required=True, help='new CSV filename prefix')
    config = parser.parse_args()
    if any(not math.isfinite(value) or value <= 0 for value in (
            config.frequency, config.duration, config.discovery_timeout)):
        parser.error('frequency, duration and discovery timeout must be finite and positive')
    if not math.isfinite(config.drain) or config.drain < 0:
        parser.error('drain must be finite and nonnegative')
    if not 4 <= config.payload <= 1024 or config.depth < 1 or config.baud < 1:
        parser.error('payload must be 4 to 1024 bytes, depth and baud must be positive')
    if config.duration * config.frequency > 2_000_000:
        parser.error('use a duration and frequency that produce at most 2 million samples')
    for suffix in ('_summary.csv', '_samples.csv'):
        if Path(config.output + suffix).exists():
            parser.error('output CSV already exists')

    rclpy.init()
    node = EchoBenchmark(config)
    try:
        discovery_deadline = time.monotonic() + config.discovery_timeout
        while not (node.publisher.get_subscription_count()
                   and node.count_publishers('/stm32/benchmark_out')):
            if time.monotonic() >= discovery_deadline:
                raise SystemExit('Benchmark topics were not discovered with matching QoS')
            rclpy.spin_once(node, timeout_sec=0.05)

        start_ns = time.monotonic_ns()
        send_ns = max(1, round(config.duration * 1e9))
        observation_ns = send_ns + round(config.drain * 1e9)
        interval_ns = max(1, round(1e9 / config.frequency))
        next_send = start_ns
        while (now := time.monotonic_ns()) < start_ns + send_ns:
            if now >= next_send:
                node.send()
                next_send += ((now - next_send) // interval_ns + 1) * interval_ns
            wake = min(next_send, start_ns + send_ns)
            rclpy.spin_once(node, timeout_sec=max(0, wake - time.monotonic_ns()) / 1e9)
        while (remaining := start_ns + observation_ns - time.monotonic_ns()) > 0:
            rclpy.spin_once(node, timeout_sec=min(remaining / 1e9, 0.05))
        write_results(config, node.stats, send_ns, observation_ns)
    finally:
        node.destroy_node()
        if rclpy.ok():
            rclpy.shutdown()


if __name__ == '__main__':
    main()
