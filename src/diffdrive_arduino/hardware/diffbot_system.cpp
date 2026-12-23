// Copyright 2021 ros2_control Development Team
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include "diffdrive_arduino/diffbot_system.hpp"

#include <chrono>
#include <cmath>
#include <limits>
#include <memory>
#include <thread>
#include <vector>

#include "hardware_interface/types/hardware_interface_type_values.hpp"
#include "rclcpp/rclcpp.hpp"

namespace diffdrive_arduino
{
hardware_interface::CallbackReturn DiffDriveArduinoHardware::on_init(
  const hardware_interface::HardwareInfo & info)
{
  if (
    hardware_interface::SystemInterface::on_init(info) !=
    hardware_interface::CallbackReturn::SUCCESS)
  {
    return hardware_interface::CallbackReturn::ERROR;
  }


  cfg_.left_wheel_name = info_.hardware_parameters["left_wheel_name"];
  cfg_.right_wheel_name = info_.hardware_parameters["right_wheel_name"];
  cfg_.loop_rate = std::stof(info_.hardware_parameters["loop_rate"]);
  cfg_.device1 = info_.hardware_parameters["device1"];
  cfg_.device2 = info_.hardware_parameters["device2"];
  cfg_.baud_rate = std::stoi(info_.hardware_parameters["baud_rate"]);
  cfg_.timeout_ms = std::stoi(info_.hardware_parameters["timeout_ms"]);
  

  wheel_l_.setup(cfg_.left_wheel_name);
  wheel_r_.setup(cfg_.right_wheel_name);


  for (const hardware_interface::ComponentInfo & joint : info_.joints)
  {
    // DiffBotSystem has exactly two states and one command interface on each joint
    if (joint.command_interfaces.size() != 1)
    {
      RCLCPP_FATAL(
        rclcpp::get_logger("DiffDriveArduinoHardware"),
        "Joint '%s' has %zu command interfaces found. 1 expected.", joint.name.c_str(),
        joint.command_interfaces.size());
      return hardware_interface::CallbackReturn::ERROR;
    }

    if (joint.command_interfaces[0].name != hardware_interface::HW_IF_VELOCITY)
    {
      RCLCPP_FATAL(
        rclcpp::get_logger("DiffDriveArduinoHardware"),
        "Joint '%s' have %s command interfaces found. '%s' expected.", joint.name.c_str(),
        joint.command_interfaces[0].name.c_str(), hardware_interface::HW_IF_VELOCITY);
      return hardware_interface::CallbackReturn::ERROR;
    }

    if (joint.state_interfaces.size() != 2)
    {
      RCLCPP_FATAL(
        rclcpp::get_logger("DiffDriveArduinoHardware"),
        "Joint '%s' has %zu state interface. 2 expected.", joint.name.c_str(),
        joint.state_interfaces.size());
      return hardware_interface::CallbackReturn::ERROR;
    }

    if (joint.state_interfaces[0].name != hardware_interface::HW_IF_POSITION)
    {
      RCLCPP_FATAL(
        rclcpp::get_logger("DiffDriveArduinoHardware"),
        "Joint '%s' have '%s' as first state interface. '%s' expected.", joint.name.c_str(),
        joint.state_interfaces[0].name.c_str(), hardware_interface::HW_IF_POSITION);
      return hardware_interface::CallbackReturn::ERROR;
    }

    if (joint.state_interfaces[1].name != hardware_interface::HW_IF_VELOCITY)
    {
      RCLCPP_FATAL(
        rclcpp::get_logger("DiffDriveArduinoHardware"),
        "Joint '%s' have '%s' as second state interface. '%s' expected.", joint.name.c_str(),
        joint.state_interfaces[1].name.c_str(), hardware_interface::HW_IF_VELOCITY);
      return hardware_interface::CallbackReturn::ERROR;
    }
  }

  return hardware_interface::CallbackReturn::SUCCESS;
}

std::vector<hardware_interface::StateInterface> DiffDriveArduinoHardware::export_state_interfaces()
{
  std::vector<hardware_interface::StateInterface> state_interfaces;

  state_interfaces.emplace_back(hardware_interface::StateInterface(
    wheel_l_.name, hardware_interface::HW_IF_POSITION, &wheel_l_.pos));
  state_interfaces.emplace_back(hardware_interface::StateInterface(
    wheel_l_.name, hardware_interface::HW_IF_VELOCITY, &wheel_l_.vel));

  state_interfaces.emplace_back(hardware_interface::StateInterface(
    wheel_r_.name, hardware_interface::HW_IF_POSITION, &wheel_r_.pos));
  state_interfaces.emplace_back(hardware_interface::StateInterface(
    wheel_r_.name, hardware_interface::HW_IF_VELOCITY, &wheel_r_.vel));

  return state_interfaces;
}

std::vector<hardware_interface::CommandInterface> DiffDriveArduinoHardware::export_command_interfaces()
{
  std::vector<hardware_interface::CommandInterface> command_interfaces;

  command_interfaces.emplace_back(hardware_interface::CommandInterface(
    wheel_l_.name, hardware_interface::HW_IF_VELOCITY, &wheel_l_.cmd));

  command_interfaces.emplace_back(hardware_interface::CommandInterface(
    wheel_r_.name, hardware_interface::HW_IF_VELOCITY, &wheel_r_.cmd));

  return command_interfaces;
}

hardware_interface::CallbackReturn DiffDriveArduinoHardware::on_configure(
  const rclcpp_lifecycle::State & /*previous_state*/)
{
  RCLCPP_INFO(rclcpp::get_logger("DiffDriveArduinoHardware"), "Configuring ...please wait...");
  try
  {
    comms_.disconnect();
    comms_.connect(cfg_.device1, cfg_.device2, cfg_.baud_rate, cfg_.timeout_ms);
    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    const auto deadline = start + std::chrono::seconds(10);
    bool left = false, right = false;
    bool retried = false;
    bool boot_left = false, boot_right = false;
    auto quiet_until = start + std::chrono::seconds(3);
    int consecutive = 0;
    while (rclcpp::ok() && Clock::now() < deadline)
    {
      const auto next = Clock::now() + std::chrono::milliseconds(200);
      // Avoid sending commands during boot. Allow firmware without a banner.
      if (Clock::now() < quiet_until)
      {
        comms_.poll_boot_messages(boot_left, boot_right);
        if (!boot_left || !boot_right)
        {
          std::this_thread::sleep_until(next);
          continue;
        }
      }
      comms_.probe_encoders(left, right);
      if (!retried && (!left || !right) && Clock::now() >= start + std::chrono::seconds(5))
      {
        RCLCPP_WARN(
          rclcpp::get_logger("DiffDriveArduinoHardware"),
          "Retrying unresponsive ports (reopen left=%d, right=%d)", !left, !right);
        comms_.reopen_unresponsive(left, right, cfg_.device1, cfg_.device2, cfg_.baud_rate);
        boot_left = left;
        boot_right = right;
        quiet_until = Clock::now() + std::chrono::seconds(3);
        retried = true;
      }
      consecutive = left && right ? consecutive + 1 : 0;
      if (consecutive == 2 && Clock::now() <= deadline)
      {
        RCLCPP_INFO(
          rclcpp::get_logger("DiffDriveArduinoHardware"),
          "Both encoders ready after %.2f s",
          std::chrono::duration<double>(Clock::now() - start).count());
        return hardware_interface::CallbackReturn::SUCCESS;
      }
      if (next >= deadline)
      {
        break;
      }
      std::this_thread::sleep_until(next);
    }
    RCLCPP_ERROR(
      rclcpp::get_logger("DiffDriveArduinoHardware"),
      "Encoder startup failed (last valid replies: left=%d, right=%d)", left, right);
  }
  catch (const std::exception &error)
  {
    RCLCPP_ERROR(
      rclcpp::get_logger("DiffDriveArduinoHardware"), "Failed to connect: %s", error.what());
  }
  comms_.disconnect();
  return hardware_interface::CallbackReturn::ERROR;
}

hardware_interface::CallbackReturn DiffDriveArduinoHardware::on_cleanup(
  const rclcpp_lifecycle::State & /*previous_state*/)
{
  RCLCPP_INFO(rclcpp::get_logger("DiffDriveArduinoHardware"), "Cleaning up ...please wait...");
  comms_.disconnect();
  RCLCPP_INFO(rclcpp::get_logger("DiffDriveArduinoHardware"), "Successfully cleaned up!");

  return hardware_interface::CallbackReturn::SUCCESS;
}


hardware_interface::CallbackReturn DiffDriveArduinoHardware::on_activate(
  const rclcpp_lifecycle::State & /*previous_state*/)
{
  RCLCPP_INFO(rclcpp::get_logger("DiffDriveArduinoHardware"), "Activating ...please wait...");
  if (!comms_.connected())
  {
    return hardware_interface::CallbackReturn::ERROR;
  }
  first_read_ = true;
  RCLCPP_INFO(rclcpp::get_logger("DiffDriveArduinoHardware"), "Successfully activated!");

  return hardware_interface::CallbackReturn::SUCCESS;
}

hardware_interface::CallbackReturn DiffDriveArduinoHardware::on_deactivate(
  const rclcpp_lifecycle::State & /*previous_state*/)
{
  RCLCPP_INFO(rclcpp::get_logger("DiffDriveArduinoHardware"), "Deactivating ...please wait...");
  if (comms_.connected() && !comms_.set_motor_values(0.0F, 0.0F))
  {
    RCLCPP_ERROR(rclcpp::get_logger("DiffDriveArduinoHardware"), "Failed to stop motors");
    return hardware_interface::CallbackReturn::ERROR;
  }
  RCLCPP_INFO(rclcpp::get_logger("DiffDriveArduinoHardware"), "Successfully deactivated!");

  return hardware_interface::CallbackReturn::SUCCESS;
}

hardware_interface::return_type DiffDriveArduinoHardware::read(
  const rclcpp::Time & /*time*/, const rclcpp::Duration & period)
{
  if (!comms_.connected())
  {
    return hardware_interface::return_type::ERROR;
  }
  double left_position = 0.0;
  double right_position = 0.0;
  if (!comms_.read_encoder_values(left_position, right_position))
  {
    RCLCPP_ERROR(rclcpp::get_logger("DiffDriveArduinoHardware"), "Failed to read wheel positions");
    return hardware_interface::return_type::ERROR;
  }

  right_position *= -1.0;
  if (!std::isfinite(left_position) || !std::isfinite(right_position))
  {
    RCLCPP_ERROR(rclcpp::get_logger("DiffDriveArduinoHardware"), "Non-finite encoder position");
    return hardware_interface::return_type::ERROR;
  }
  const double dt = period.seconds();
  if (dt <= 0.0)
  {
    RCLCPP_ERROR(rclcpp::get_logger("DiffDriveArduinoHardware"), "Invalid control period");
    return hardware_interface::return_type::ERROR;
  }

  if (first_read_)
  {
    // Start at zero and preserve the last published positions across reactivation.
    left_offset_ = left_position - wheel_l_.pos;
    right_offset_ = right_position - wheel_r_.pos;
    wheel_l_.vel = 0.0;
    wheel_r_.vel = 0.0;
    first_read_ = false;
    return hardware_interface::return_type::OK;
  }
  left_position -= left_offset_;
  right_position -= right_offset_;
  wheel_l_.vel = (left_position - wheel_l_.pos) / dt;
  wheel_r_.vel = (right_position - wheel_r_.pos) / dt;
  wheel_l_.pos = left_position;
  wheel_r_.pos = right_position;

  return hardware_interface::return_type::OK;
}

hardware_interface::return_type diffdrive_arduino ::DiffDriveArduinoHardware::write(
  const rclcpp::Time & /*time*/, const rclcpp::Duration & /*period*/)
{
  if (!comms_.connected())
  {
    return hardware_interface::return_type::ERROR;
  }

  float motor_l_value = (wheel_l_.cmd);
  float motor_r_value = (wheel_r_.cmd)*-1;
  if (!comms_.set_motor_values(motor_l_value, motor_r_value))
  {
    RCLCPP_ERROR(rclcpp::get_logger("DiffDriveArduinoHardware"), "Failed to send motor commands");
    return hardware_interface::return_type::ERROR;
  }

  return hardware_interface::return_type::OK;
}

}  // namespace diffdrive_arduino

#include "pluginlib/class_list_macros.hpp"
PLUGINLIB_EXPORT_CLASS(
  diffdrive_arduino::DiffDriveArduinoHardware, hardware_interface::SystemInterface)
