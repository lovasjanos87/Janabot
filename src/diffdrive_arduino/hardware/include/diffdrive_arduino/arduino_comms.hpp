#ifndef DIFFDRIVE_ARDUINO_ARDUINO_COMMS_HPP
#define DIFFDRIVE_ARDUINO_ARDUINO_COMMS_HPP

#include <cmath>
#include <sstream>
#include <string>
#include <exception>
// #include <cstdlib>
#include <libserial/SerialPort.h>
#include <iostream>


LibSerial::BaudRate convert_baud_rate(int baud_rate)
{
  // Just handle some common baud rates
  switch (baud_rate)
  {
    case 1200: return LibSerial::BaudRate::BAUD_1200;
    case 1800: return LibSerial::BaudRate::BAUD_1800;
    case 2400: return LibSerial::BaudRate::BAUD_2400;
    case 4800: return LibSerial::BaudRate::BAUD_4800;
    case 9600: return LibSerial::BaudRate::BAUD_9600;
    case 19200: return LibSerial::BaudRate::BAUD_19200;
    case 38400: return LibSerial::BaudRate::BAUD_38400;
    case 57600: return LibSerial::BaudRate::BAUD_57600;
    case 115200: return LibSerial::BaudRate::BAUD_115200;
    case 230400: return LibSerial::BaudRate::BAUD_230400;
    default:
      std::cout << "Error! Baud rate " << baud_rate << " not supported! Default to 57600" << std::endl;
      return LibSerial::BaudRate::BAUD_57600;
  }
}

class ArduinoComms
{

public:

  ArduinoComms() = default;

  void connect(const std::string &serial_device1,const std::string &serial_device2, int32_t baud_rate, int32_t timeout_ms)
  {
    timeout_ms_ = timeout_ms;
    try
    {
      serial1_conn_.Open(serial_device1);
      serial1_conn_.SetBaudRate(convert_baud_rate(baud_rate));
      serial2_conn_.Open(serial_device2);
      serial2_conn_.SetBaudRate(convert_baud_rate(baud_rate));
    }
    catch (...)
    {
      disconnect();
      throw;
    }
  }

  void reopen_unresponsive(
    bool left_ready, bool right_ready, const std::string &device1,
    const std::string &device2, int32_t baud_rate)
  {
    if (!left_ready)
    {
      serial1_conn_.Close();
      serial1_conn_.Open(device1);
      serial1_conn_.SetBaudRate(convert_baud_rate(baud_rate));
    }
    if (!right_ready)
    {
      serial2_conn_.Close();
      serial2_conn_.Open(device2);
      serial2_conn_.SetBaudRate(convert_baud_rate(baud_rate));
    }
  }

  static bool boot_message(LibSerial::SerialPort &port)
  {
    if (!port.IsDataAvailable())
    {
      return false;
    }
    std::string line;
    try
    {
      port.ReadLine(line, '\n', 20);
      return line.find("Sensor ready") != std::string::npos;
    }
    catch (const LibSerial::ReadTimeout &)
    {
      return false;
    }
  }

  void poll_boot_messages(bool &left, bool &right)
  {
    left = left || boot_message(serial1_conn_);
    right = right || boot_message(serial2_conn_);
  }

  bool probe_encoder(LibSerial::SerialPort &port)
  {
    // Drop boot banners and late replies from previous startup attempts.
    port.FlushInputBuffer();
    port.Write("a\n");
    std::string response;
    try
    {
      port.ReadLine(response, '\n', timeout_ms_);
    }
    catch (const LibSerial::ReadTimeout &)
    {
      return false;
    }
    double position;
    return parse_number(response, position) && std::isfinite(position);
  }

  void probe_encoders(bool &left, bool &right)
  {
    left = probe_encoder(serial1_conn_);
    right = probe_encoder(serial2_conn_);
  }

  void disconnect()
  {
    if (serial1_conn_.IsOpen())
    {
      serial1_conn_.Close();
    }
    if (serial2_conn_.IsOpen())
    {
      serial2_conn_.Close();
    }
  }

  bool connected() const
  {
    return serial1_conn_.IsOpen() && serial2_conn_.IsOpen();
  }


  bool send_msg1(const std::string &msg_to_send, std::string &response)
  {
    if (!serial1_conn_.IsOpen())
    {
      return false;
    }
    response.clear();
    try
    {
      serial1_conn_.Write(msg_to_send);
      serial1_conn_.ReadLine(response, '\n', timeout_ms_);
      return true;
    }
    catch (const std::exception &error)
    {
      std::cerr << "Serial 1 transaction failed: " << error.what() << std::endl;
      return false;
    }
  }

  bool send_msg2(const std::string &msg_to_send, std::string &response)
  {
    if (!serial2_conn_.IsOpen())
    {
      return false;
    }
    response.clear();
    try
    {
      serial2_conn_.Write(msg_to_send);
      serial2_conn_.ReadLine(response, '\n', timeout_ms_);
      return true;
    }
    catch (const std::exception &error)
    {
      std::cerr << "Serial 2 transaction failed: " << error.what() << std::endl;
      return false;
    }
  }



  bool parse_number(const std::string &response, double &value) const
  {
    try
    {
      std::size_t parsed_characters = 0;
      value = std::stod(response, &parsed_characters);
      return response.find_first_not_of(" \t\r\n", parsed_characters) == std::string::npos;
    }
    catch (const std::exception &)
    {
      return false;
    }
  }

  bool read_encoder_values(double &val_1, double &val_2)
  {
    std::string response1;
    std::string response2;
    double parsed_val_1 = 0.0;
    double parsed_val_2 = 0.0;

    if (!send_msg1("a\n", response1) || !send_msg2("a\n", response2) ||
      !parse_number(response1, parsed_val_1) || !parse_number(response2, parsed_val_2))
    {
      return false;
    }

    val_1 = parsed_val_1;
    val_2 = parsed_val_2;
    return true;
  }
  bool set_motor_values(float val_1, float val_2)
  {
    std::stringstream ss;
    std::stringstream ss2;
    std::string response1;
    std::string response2;
    ss << "t " << val_1 << "\n";
    ss2 << "t " << val_2 << "\n";
    const bool motor1_ok = send_msg1(ss.str(), response1);
    const bool motor2_ok = send_msg2(ss2.str(), response2);
    return motor1_ok && motor2_ok;
  }

private:
    LibSerial::SerialPort serial1_conn_;
    LibSerial::SerialPort serial2_conn_;
    int timeout_ms_;
};

#endif // DIFFDRIVE_ARDUINO_ARDUINO_COMMS_HPP
