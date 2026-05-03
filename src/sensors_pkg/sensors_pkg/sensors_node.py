import rclpy
from rclpy.node import Node
from std_msgs.msg import Float32, Bool, Int32, String
import serial
import time

class SensorsNode(Node):
    def __init__(self):
        super().__init__('sensors_node_py')
        
        self.temp_pub = self.create_publisher(Float32, 'sensor/temperature', 10)
        self.hum_pub = self.create_publisher(Float32, 'sensor/humidity', 10)
        self.flood_pub = self.create_publisher(Bool, 'sensor/flood', 10)
        self.gas_pub = self.create_publisher(Int32, 'sensor/gas', 10)
        
        self.auth_sub = self.create_subscription(String, 'sensor/door_control', self.auth_callback, 10)
        self.get_logger().info("✅ Nodul a pornit! Astept comenzi pe '/sensor/door_control'...")
        
        try:
            self.ser = serial.Serial('/dev/ttyACM0', 115200, timeout=1)
            time.sleep(1)
            self.ser.flushInput()
            self.get_logger().info("✅ Conectat la placa Arduino pe USB!")
        except Exception as e:
            self.get_logger().error(f"❌ EROARE USB. Nu m-am putut conecta: {e}")
            self.ser = None

        self.create_timer(0.1, self.read_data)

    def auth_callback(self, msg):
        self.get_logger().info(f"▶ Am primit din ROS 2: {msg.data}")
        if self.ser is not None:
            try:
                command = f"U:{msg.data}\n"
                self.ser.write(command.encode('utf-8'))
                self.ser.flush()
                self.get_logger().info(f"▶ Trimis la Arduino: {command.strip()}")
            except Exception as e:
                self.get_logger().error(f"Eroare Serial: {e}")

    def read_data(self):
        if self.ser is not None and self.ser.in_waiting > 0:
            try:
                line = self.ser.readline().decode('utf-8', errors='ignore').strip()
                if ":" in line:
                    parts = line.split(":")
                    if len(parts) == 2:
                        prefix = parts[0]
                        val = float(parts[1])
                        if prefix == "T":
                            self.temp_pub.publish(Float32(data=val))
                        elif prefix == "H":
                            self.hum_pub.publish(Float32(data=val))
                        elif prefix == "W":
                            self.flood_pub.publish(Bool(data=bool(val)))
                        elif prefix == "G":
                            self.gas_pub.publish(Int32(data=int(val)))
            except Exception:
                pass

def main(args=None):
    # 👇 ASTA ESTE DOVADA CĂ RULEAZĂ CODUL NOU 👇
    print("🚀🚀🚀 [DEBUG] FIȘIERUL NOU ESTE ÎNCĂRCAT ȘI RULEAZĂ! 🚀🚀🚀", flush=True)
    
    rclpy.init(args=args)
    node = SensorsNode()
    rclpy.spin(node)
    if node.ser:
        node.ser.close()
    node.destroy_node()
    rclpy.shutdown()

if __name__ == '__main__':
    main()