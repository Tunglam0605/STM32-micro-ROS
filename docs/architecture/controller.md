# Controller architecture

The research application links against a separately supplied STM32F407 board
package. CMake builds the CMSIS startup, SPL, the FreeRTOS kernel, and selected
board drivers. The application addresses a board interface for serial I/O and
the status LED. Board address, clock, startup selection and vendor-specific
integration are configured locally. The firmware starts independently of ROS
and contains no vehicle control loop.

## Board package and application runtime

Keep the complete supplied BSP tree in the local board package. The bench
target links the drivers it uses. Its generated serial translation unit combines
the existing BSP COM driver with the private DMA adapter outside that tree.
The adapter supplies transport callbacks and owns the receive IRQ integration.

`firmware/main.c` initializes the platform clock services and starts the
FreeRTOS scheduler. `firmware/application/app_runtime.c` selects and creates the
bench tasks before the scheduler starts. The baseline mode creates the
realtime and monitor tasks. The serial-bench and micro-ROS modes each add
their own communications task.

For a vehicle integration, the vehicle runtime would create the micro-ROS
task after initializing its platform services. Select the transport owner
before starting application tasks and arrange the clock, IRQ and telemetry
dependencies with that runtime. Bench realtime statistics describe a hardware
timer test task. Vehicle telemetry would come from the vehicle runtime's
own state snapshots. The micro-ROS task continues to own the ROS calls.

## Execution

A high-priority FreeRTOS task receives a 1 kHz hardware-timer notification and
measures execution with the DWT counter. The medium-priority communications
task owns the transport and all ROS entities. A low-priority task samples
memory and scheduler statistics. A bounded snapshot carries telemetry across
tasks. The communications task polls for the Agent and owns reverse-order
cleanup of partially initialized entities.

## Serial path

The transport uses stream framing over a dedicated half-duplex serial port.
RX uses a DMA ring and a cumulative producer counter tracked at DMA boundaries.
UART IDLE and DMA interrupts wake the reader. UART or DMA errors invalidate the
affected data and restart the receive path at a known boundary. TX uses the
board DMA driver with an SRAM staging buffer held until completion or abort.
The board reports completion after the USART shifts the final stop bit.

Initial validation uses 230400 baud. Each subsequent rate must pass electrical
turnaround, interoperability, sustained traffic and realtime tests. Simultaneous
Agent and MCU traffic can collide on a half-duplex line. Qualification begins
with one-way traffic and request-response. Reliable bidirectional traffic needs
direct observation of the bus before selecting any scheduling changes.

## Build and acceptance

Use a Cortex-M4F hard-float ABI for the kernel port, application and middleware.
The linker reserves an interrupt stack and checks Flash and SRAM bounds.
A board-specific preset binds the application origin without altering the
bootloader. Bench qualification covers reset and handoff, inactive actuator
outputs, LED identification, serial directions, ROS entities, reconnection,
timing under load and 24-hour endurance. The build and bench gates produce
separate evidence. The public tree contains only research code and generic
interfaces.
