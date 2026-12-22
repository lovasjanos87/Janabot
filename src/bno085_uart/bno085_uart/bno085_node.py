import rclpy
from rclpy.node import Node

import serial

from sensor_msgs.msg import Imu


class BNO085Node(Node):

    def __init__(self):
        super().__init__('bno085_node')

        self.publisher_ = self.create_publisher(
            Imu,
            '/imu/data',
            10
        )

        self.serial_port = serial.Serial(
            '/dev/serial/by-id/usb-1a86_USB_Serial-if00-port0',
            115200,
            timeout=1
        )

        self.timer = self.create_timer(
            0.1,
            self.timer_callback
        )

        self.get_logger().info("BNO085 node started")

    def timer_callback(self):

        try:
            line = self.serial_port.readline().decode(
                'utf-8',
                errors='ignore'
            ).strip()

            if not line.startswith("DATA1,"):
                return

            parts = line.split(',')

            if len(parts) != 6:
                return

            qx = float(parts[1])
            qy = float(parts[2])
            qz = float(parts[3])
            qw = float(parts[4])

            accuracy = float(parts[5])

            imu = Imu()

            imu.header.stamp = self.get_clock().now().to_msg()
            imu.header.frame_id = "imu_link"

            # Quaternion orientation
            imu.orientation.x = qx
            imu.orientation.y = qy
            imu.orientation.z = qz
            imu.orientation.w = qw

            # Covariance derived from accuracy
            cov = max(accuracy * accuracy, 0.0001)

            imu.orientation_covariance = [
                cov, 0.0, 0.0,
                0.0, cov, 0.0,
                0.0, 0.0, cov * 2.0
            ]

            # Unknown angular velocity
            imu.angular_velocity_covariance = [
                -1.0, 0.0, 0.0,
                0.0, -1.0, 0.0,
                0.0, 0.0, -1.0
            ]

            # Unknown linear acceleration
            imu.linear_acceleration_covariance = [
                -1.0, 0.0, 0.0,
                0.0, -1.0, 0.0,
                0.0, 0.0, -1.0
            ]

            self.publisher_.publish(imu)

        except Exception as e:
            self.get_logger().warn(f"Serial parse error: {e}")


def main(args=None):

    rclpy.init(args=args)

    node = BNO085Node()

    rclpy.spin(node)

    node.destroy_node()

    rclpy.shutdown()


if __name__ == '__main__':
    main()
