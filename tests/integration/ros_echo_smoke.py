#!/usr/bin/env python3
"""Exercise the benchmark pipeline with an in-process ROS echo fixture."""
import csv
import os
import subprocess
import sys
import tempfile
import threading
from pathlib import Path

import rclpy
from rclpy.executors import SingleThreadedExecutor
from rclpy.qos import QoSProfile, ReliabilityPolicy
from std_msgs.msg import UInt8MultiArray


def main():
    os.environ.setdefault('ROS_LOCALHOST_ONLY', '1')
    rclpy.init()
    node = rclpy.create_node('test_echo_fixture')
    qos = QoSProfile(depth=16, reliability=ReliabilityPolicy.BEST_EFFORT)
    publisher = node.create_publisher(UInt8MultiArray, '/stm32/benchmark_out', qos)
    node.create_subscription(UInt8MultiArray, '/stm32/benchmark_in', publisher.publish, qos)
    executor = SingleThreadedExecutor()
    executor.add_node(node)
    thread = threading.Thread(target=executor.spin)
    thread.start()
    try:
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / 'echo'
            subprocess.run([sys.executable, '-m', 'stm32_benchmark.echo',
                            '--payload', '1024', '--frequency', '20', '--duration', '0.5',
                            '--drain', '0.3', '--output', str(output)], check=True, timeout=20)
            with output.with_name('echo_summary.csv').open(newline='') as file:
                result = next(csv.DictReader(file))
            assert int(result['sent']) >= 5, result
            assert result['sent'] == result['received'], result
            assert int(result['ros_serialized_bytes']) > 1024, result
            samples = output.with_name('echo_samples.csv')
            chart = output.with_name('echo_rtt.png')
            subprocess.run([sys.executable, '-m', 'stm32_benchmark.plot', str(samples),
                            str(chart)], check=True, timeout=20)
            assert chart.read_bytes().startswith(b'\x89PNG\r\n\x1a\n')
    finally:
        executor.shutdown()
        thread.join()
        node.destroy_node()
        rclpy.shutdown()


if __name__ == '__main__':
    main()
