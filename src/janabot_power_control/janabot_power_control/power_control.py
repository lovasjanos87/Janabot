import math
import time

import rclpy
from rclpy.clock import Clock, ClockType
from rclpy.executors import ExternalShutdownException
from rclpy.node import Node
import serial


class PowerNode(Node):
    def __init__(self):
        super().__init__('power_control')
        port = self.declare_parameter('port', '/dev/ttyUSB-arduino1.3').value
        baud = self.declare_parameter('baud_rate', 115200).value
        startup = self.declare_parameter('startup_delay_s', 2.0).value
        period = self.declare_parameter('watchdog_period_s', 1.0).value
        self.delay = self.declare_parameter('relay2_delay_s', 13.0).value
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
            self.relay2_sent = False
            self.timer = self.create_timer(
                period, self.timer_callback, clock=Clock(clock_type=ClockType.STEADY_TIME))
            self.get_logger().info(f'USB relay command sent, watchdog period {period} s')
        except BaseException:
            self.serial_port.close()
            raise

    def timer_callback(self):
        # Az első relé fenntartó jele a második kapcsolása után is szükséges.
        if not self.relay2_sent and time.monotonic() - self.started >= self.delay:
            self.serial_port.write(b'ac')
            self.relay2_sent = True
            self.get_logger().info('POWER_ON_OK (LiDAR/BLDC relay command sent)')
        else:
            self.serial_port.write(b'a')

    def destroy_node(self):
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
