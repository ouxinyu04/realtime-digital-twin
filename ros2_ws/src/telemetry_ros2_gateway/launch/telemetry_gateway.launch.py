from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node
from launch_ros.parameter_descriptions import ParameterValue


def generate_launch_description():
    return LaunchDescription([
        DeclareLaunchArgument('server_host', default_value='127.0.0.1'),
        DeclareLaunchArgument('server_port', default_value='9200'),
        DeclareLaunchArgument('reconnect_delay_ms', default_value='1000'),
        Node(
            package='telemetry_ros2_gateway',
            executable='telemetry_gateway_node',
            name='telemetry_gateway',
            output='screen',
            parameters=[{
                'server_host': LaunchConfiguration('server_host'),
                'server_port': ParameterValue(
                    LaunchConfiguration('server_port'), value_type=int),
                'reconnect_delay_ms': ParameterValue(
                    LaunchConfiguration('reconnect_delay_ms'),
                    value_type=int),
            }],
        ),
    ])
