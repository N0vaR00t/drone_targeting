# Образ борту (ДЗ 13): збирає workspace ROS 2 із тек ros2/ і запускає борт launch-файлом.
# Наданий файл. Контекст збирання — корінь проєкту (див. docker-compose.yml).
FROM ros:jazzy
WORKDIR /ws
COPY . /ws/src/project
# Корінь проєкту має власний CMakeLists.txt — colcon шукає пакети лише в ros2/.
RUN . /opt/ros/jazzy/setup.sh \
 && colcon build --base-paths src/project/ros2 --cmake-args -DCMAKE_BUILD_TYPE=Release
# Ноди одного контейнера знаходять одна одну лише в його межах.
ENV ROS_AUTOMATIC_DISCOVERY_RANGE=LOCALHOST
RUN mkdir -p /state
# exec: ros2 launch отримує сигнал зупинки контейнера напряму й коректно зупиняє ноди.
CMD ["bash", "-c", ". install/setup.sh && exec ros2 launch core_adapter_ros onboard.launch.py"]