import rclpy
from rclpy.node import Node
import serial



class PowerNode(Node):
    def __init__(self):
        super().__init__('power_control')
        self.serial_port = serial.Serial('/dev/ttyUSB-arduino1.3', 115200, timeout=5)
        self.timer = self.create_timer(1, self.timer_callback)
        
        self.szamlal = 0

    def timer_callback(self):
            

            cmd_string = str("a")  #relé1 USB eszközök
            self.serial_port.write(cmd_string.encode("utf-8"))
            
            if self.szamlal == 13:
                cmd_string = str("c") #relé2 Lidar, BLDC
                self.serial_port.write(cmd_string.encode("utf-8"))
                self.get_logger().info('POWER_ON_OK')  

            self.szamlal += 1
        
            

def main(args=None):
    rclpy.init(args=args)
    serial_node = PowerNode()
    rclpy.spin(serial_node)
    serial_node.destroy_node()
    rclpy.shutdown()

if __name__ == '__main__':
    main()