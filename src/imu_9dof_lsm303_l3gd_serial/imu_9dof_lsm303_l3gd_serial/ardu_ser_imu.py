import rclpy
from rclpy.node import Node
import serial
from sensor_msgs.msg import Imu, MagneticField


class SerialIMUNode(Node):
    def __init__(self):
        super().__init__('serial_imu_node')

        # Publishers
        self.imu_pub = self.create_publisher(Imu, 'imu/data_raw', 10)
        self.mag_pub = self.create_publisher(MagneticField, 'imu/mag', 10)

        # Serial
        self.serial_port = serial.Serial(
            '/dev/ttyUSB-arduino1.1.2',
            115200,
            timeout=1
        )

        # Timer
        self.timer = self.create_timer(0.1, self.timer_callback)  # 10 Hz

        # -------------------------
        # Gyro bias calibration
        # -------------------------
        self.bias_samples = 0
        self.bias_accum_z = 0.0
        self.gyro_bias_z = 0.0
        self.bias_calibrated = False

        # -------------------------
        # Scaling constants (CHECK YOUR SENSOR!)
        # -------------------------
        self.ACC_SCALE = 0.000612915625   # m/s^2 per bit (your value)
        self.MAG_SCALE = 0.000016         # Tesla per bit (approx, adjust if needed)
        self.GYRO_SCALE = 0.000152716375  # rad/s per bit (your current)

        self.get_logger().info("IMU Serial Node started")

    def timer_callback(self):

        # Send request
        self.serial_port.write(b"send\n")

        line = self.serial_port.readline().decode('utf-8').strip()

        if len(line) < 10:
            return

        try:
            data = [int(x) for x in line.split(',')]
            if len(data) < 9:
                return
        except:
            return

        # -------------------------
        # RAW VALUES
        # -------------------------
        ax = data[0] * self.ACC_SCALE
        ay = data[1] * self.ACC_SCALE
        az = data[2] * self.ACC_SCALE

        mx = data[3] * self.MAG_SCALE
        my = data[4] * self.MAG_SCALE
        mz = data[5] * self.MAG_SCALE

        gx = data[6] * self.GYRO_SCALE
        gy = data[7] * self.GYRO_SCALE
        gz = data[8] * self.GYRO_SCALE

        # -------------------------
        # GYRO BIAS CALIBRATION
        # -------------------------
        if not self.bias_calibrated:
            self.bias_accum_z += gz
            self.bias_samples += 1

            if self.bias_samples > 300:  # ~3 seconds at 100Hz
                self.gyro_bias_z = self.bias_accum_z / self.bias_samples
                self.bias_calibrated = True
                self.get_logger().info(
                    f"Gyro bias calibrated: {self.gyro_bias_z:.6f} rad/s"
                )
            return

        # Apply bias correction
        gz -= self.gyro_bias_z

        # -------------------------
        # IMU MESSAGE
        # -------------------------
        imu = Imu()
        imu.header.stamp = self.get_clock().now().to_msg()
        imu.header.frame_id = "imu_link"

        imu.linear_acceleration.x = ax
        imu.linear_acceleration.y = ay
        imu.linear_acceleration.z = az

        imu.angular_velocity.x = gx
        imu.angular_velocity.y = gy
        imu.angular_velocity.z = gz

        # Covariance (reasonable defaults)
        imu.orientation_covariance = [
            0.02, 0.0, 0.0,
            0.0, 0.02, 0.0,
            0.0, 0.0, 0.08
        ]

        imu.angular_velocity_covariance = [
            0.01, 0.0, 0.0,
            0.0, 0.01, 0.0,
            0.0, 0.0, 0.01
        ]

        imu.linear_acceleration_covariance = [
            0.05, 0.0, 0.0,
            0.0, 0.05, 0.0,
            0.0, 0.0, 0.05
        ]

        self.imu_pub.publish(imu)

        # -------------------------
        # MAGNETOMETER MESSAGE
        # -------------------------
        mag = MagneticField()
        mag.header.stamp = imu.header.stamp
        mag.header.frame_id = "imu_link"

        mag.magnetic_field.x = mx
        mag.magnetic_field.y = my
        mag.magnetic_field.z = mz

        self.mag_pub.publish(mag)


def main(args=None):
    rclpy.init(args=args)
    node = SerialIMUNode()
    rclpy.spin(node)
    node.destroy_node()
    rclpy.shutdown()


if __name__ == '__main__':
    main()