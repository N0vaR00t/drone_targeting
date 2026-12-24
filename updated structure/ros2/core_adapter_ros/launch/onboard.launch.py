import os
from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch_ros.actions import Node


def generate_launch_description():
    generator_config = os.path.join(
        get_package_share_directory("scenario_generator"),
        "config",
        "generator.yaml",
    )
    adapter_config = os.path.join(
        get_package_share_directory("core_adapter_ros"),
        "config",
        "adapter.yaml",
    )

    return LaunchDescription(
        [
            Node(
                package="scenario_generator",
                executable="scenario_generator",
                parameters=[generator_config],
                output="screen",
            ),
            Node(
                package="core_adapter_ros",
                executable="core_adapter_node",
                parameters=[adapter_config],
                output="screen",
                respawn=True,
                respawn_delay=2.0,
            ),
        ]
    )