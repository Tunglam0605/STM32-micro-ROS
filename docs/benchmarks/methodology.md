# Benchmark method

Each host message begins with a 32-bit little-endian sequence ID. The other
bytes use a repeatable pattern and the firmware echoes the complete payload.
The host records send and receive timestamps from the same monotonic clock.
RTT includes the host, Agent, serial link, MCU, and DDS return path. Sequence
gaps are missing IDs before the highest received ID. Loss also includes the
missing tail after the drain window. Duplicates and out-of-order returns are
counted independently. Payload goodput divides uniquely returned payload
bytes by the observation interval, including the drain window.

Wire capacity for 8N1 is baud divided by ten. The ROS payload in the CSV
excludes CDR layout fields, XRCE metadata, framing escapes, CRC, and DDS
traffic. The benchmark records ROS serialized size from the host serializer.
Measure actual byte counts on the wire using a capture. Use those counts
to estimate overhead and compare them with application goodput. Throughput
figures and RTT describe the same two-direction echo workload.

## Bench sequence

1. Confirm the MCU part and board revision, clock, bootloader handoff, serial
   transceiver and adapter, bus bias and termination, and inactive actuator
   outputs on the bench. Check the default receive level and driver turnaround
   with an oscilloscope or logic analyzer.
2. Run the baseline at 1 kHz and record observed period min/max/mean, max
   jitter, WCET, missed releases, deadline misses, heap and stack watermarks.
   Reset timing counters between runs. Record CPU usage as an estimate derived
   from FreeRTOS idle task time.
3. Run the serial-bench image at 230400. Send a little-endian 16-bit length
   from 1 through 256 followed by exactly that many bytes, then wait for the
   unprefixed echo. Confirm the first request, sustained writes, transfer
   direction, DMA counters, and recovery. For continuous-RX validation, use
   the debugger counters while sending a controlled input burst and check
   wrap/overrun behavior.
4. Run the micro-ROS image and exercise discovery, all topic pairs, both
   services, repeat connections, and a simultaneous bidirectional run. Verify
   physical LED identification before compiling it into the image. Capture
   both directions if contention occurs.
5. Sweep the supported line rates. At each candidate, qualify one-way and
   request-response traffic before sustained concurrent tests. For ROS sweep
   10, 50, 100, 200, 500, 1000, and 2000 Hz and payloads from 4, 16, 32, 64,
   128, 256, 512, and 1024 bytes. Test both QoS builds. Record actual host send
   rate, wire baud and errors, jitter, CPU, memory, and all loss statistics.
   For the MCU-only publisher sweep, build with `-DCOUNTER_RATE_HZ=<rate>`
   and measure delivered frequency and counter gaps independently of echo.
6. Test Agent restart, cable disconnect/reconnect, MCU restart, DMA overflow,
   UART fault, and TX timeout. Track heap after each recovery. Repeat the
   reconnect cases up to 100 cycles, then run 30-minute, 2-hour, 8-hour, and
   24-hour endurance periods on the approved bench board.

Generate an RTT CDF from a sample CSV with
`ros2 run stm32_benchmark plot_benchmark RUN_samples.csv RUN_rtt.png` in
the benchmark overlay. The host smoke test uses a ROS echo fixture. Hardware
results are pending.
