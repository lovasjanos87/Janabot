# Copyright 2020 ros2_control Development Team
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

from launch import LaunchDescription
from launch.actions import IncludeLaunchDescription, RegisterEventHandler, LogInfo, TimerAction
from launch.event_handlers import OnProcessStart, OnProcessExit
from launch.substitutions import Command, FindExecutable, PathJoinSubstitution
from launch.launch_description_sources import PythonLaunchDescriptionSource
from ament_index_python.packages import get_package_share_directory

from launch_ros.actions import Node
from launch_ros.substitutions import FindPackageShare
import os

ldlidar_launch = os.path.join(
    get_package_share_directory('ldlidar_stl_ros2'),
    'launch',
    'ld06.launch.py'
)

lidar_scan = IncludeLaunchDescription(
    PythonLaunchDescriptionSource(ldlidar_launch)
)

def generate_launch_description():

    robot_description_content = Command(
        [
            PathJoinSubstitution([FindExecutable(name="xacro")]),
            " ",
            PathJoinSubstitution(
                [FindPackageShare("diffdrive_arduino"), "urdf", "diffbot.urdf.xacro"]
            ),
        ]
    )
    robot_description = {"robot_description": robot_description_content}

    robot_controllers = PathJoinSubstitution(
        [
            FindPackageShare("diffdrive_arduino"),
            "config",
            "diffbot_controllers.yaml",
        ]
    )

    control_node = Node(
        package="controller_manager",
        executable="ros2_control_node",
        parameters=[robot_controllers],
        remappings=[("~/robot_description", "/robot_description")],
        output="both",
    )
    robot_state_pub_node = Node(
        package="robot_state_publisher",
        executable="robot_state_publisher",
        output="both",
        parameters=[robot_description],
    )

    joint_state_broadcaster_spawner = Node(
        package="controller_manager",
        executable="spawner",
        arguments=["joint_state_broadcaster", "--controller-manager", "/controller_manager"],
    )

    robot_controller_spawner = Node(
        package="controller_manager",
        executable="spawner",
        arguments=["diffbot_base_controller", "--controller-manager", "/controller_manager"],
    )

    
    power_control = Node(
        package="janabot_power_control",
        executable="power_control",
    ) 

    imu_read = Node(
        package="bno085_uart",
        executable="bno085_node",
    ) 

#    lidar_scan = Node(
#        package="ldlidar_stl_ros2",
#        executable="ldlidar_stl_ros2_node",
#    )


    delay_robot_controller_before_power_on = RegisterEventHandler(
        event_handler=OnProcessStart(
            target_action=power_control,
            on_start=[
                    LogInfo(msg='Power control Node started waiting...'),
                    TimerAction(period=18.0,actions=[imu_read,lidar_scan,control_node,joint_state_broadcaster_spawner,],)
                ]
        )
    )

    delay_robot_controller_spawner_after_joint_state_broadcaster_spawner = RegisterEventHandler(
        event_handler=OnProcessExit(
            target_action=joint_state_broadcaster_spawner,
            on_exit=[robot_controller_spawner],
        )
    )

    nodes = [
        delay_robot_controller_spawner_after_joint_state_broadcaster_spawner,
        delay_robot_controller_before_power_on,
        power_control,
        robot_state_pub_node,
    ]

    return LaunchDescription(nodes)
