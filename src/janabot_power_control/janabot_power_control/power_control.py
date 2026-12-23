import math
import os
import time

import rclpy
from rclpy.clock import Clock, ClockType
from rclpy.executors import ExternalShutdownException
from rclpy.node import Node
import serial


USB_PORTS = [
    '/dev/ttyUSB-arduino1.1.3',
    '/dev/ttyUSB-arduino1.1.4',
    '/dev/serial/by-id/usb-1a86_USB_Serial-if00-port0',
    '/dev/serial/by-id/usb-Silicon_Labs_CP2102_USB_to_UART_Bridge_Controller_0001-if00-port0',
]


class PowerNode(Node):
    def __init__(self):
        super().__init__('power_control')
        port = self.declare_parameter('port', '/dev/ttyUSB-arduino1.3').value
        baud = self.declare_parameter('baud_rate', 115200).value
        startup = self.declare_parameter('startup_delay_s', 2.0).value
        period = self.declare_parameter('watchdog_period_s', 1.0).value
        self.delay = self.declare_parameter('relay2_delay_s', 0.0).value
        self.usb_timeout = self.declare_parameter('usb_timeout_s', 15.0).value
        self.ports = self.declare_parameter('required_usb_ports', USB_PORTS).value
        if not self.ports or not math.isfinite(self.usb_timeout) or self.usb_timeout <= self.delay:
            raise ValueError('USB ports required and timeout must exceed minimum relay delay')
        if not all(math.isfinite(v) and v >= 0 for v in (startup, self.delay, period)):
            raise ValueError('Delays and period must be finite and nonnegative')
        if period == 0:
            raise ValueError('Watchdog period must be positive')

        self.serial_port = serial.Serial(port, baud, exclusive=True, write_timeout=0.3)
        try:
            time.sleep(startup)
            if not rclpy.ok():
                raise ExternalShutdownException()
            self.serial_port.write(b'a')
            self.started = time.monotonic()
            clock = Clock(clock_type=ClockType.STEADY_TIME)
            self.timer = self.create_timer(period, self.timer_callback, clock=clock)
            self.usb_timer = self.create_timer(0.1, self.check_usb, clock=clock)
            self.get_logger().info(f'USB relay command sent, watchdog period {period} s')
        except BaseException:
            self.serial_port.close()
            raise

    def timer_callback(self):
        # Az első relé fenntartó jele a második kapcsolása után is szükséges.
        self.serial_port.write(b'a')

    def check_usb(self):
        elapsed = time.monotonic() - self.started
        missing = [port for port in self.ports if not os.path.exists(port)]
        if elapsed >= self.usb_timeout:
            self.usb_timer.cancel()
            self.timer.cancel()
            raise TimeoutError(f'USB startup timed out, relay 2 withheld. Missing: {missing}')
        if missing or elapsed < self.delay:
            return
        self.usb_timer.cancel()
        self.serial_port.write(b'c')
        self.get_logger().info(
            f'POWER_ON_OK (USB ports present after {elapsed:.2f} s, LiDAR/BLDC relay command sent)')

    def destroy_node(self):
        self.usb_timer.cancel()
        self.timer.cancel()
        self.serial_port.close()
        return super().destroy_node()


def main(args=None):
    rclpy.init(args=args)
    node = None
    try:
        node = PowerNode()
        rclpy.spin(node)
    except (KeyboardInterrupt, ExternalShutdownException):
        pass
    finally:
        if node is not None:
            node.destroy_node()
        rclpy.try_shutdown()


if __name__ == '__main__':
    main()
