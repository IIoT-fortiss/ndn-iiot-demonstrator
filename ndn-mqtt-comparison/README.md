# Introduction
This project illustrates a practical situation within a warehouse environment. In this scenario, there is a task server, which is responsible for generating and managing tasks that need to be accomplished. One of the key elements of this setup is the AGV (Automated Guided Vehicle), a specialized robotic vehicle designed to autonomously transport items within the warehouse.
The primary function of the task server is to assign tasks to AGVs. These tasks involve the AGVs moving from one loca-
tion to another, with the specific purpose of collecting goods from a source location and delivering them to a designated
destination. 
The coordination process involves the task server sending out task requests to available AGVs. Upon receiving a task request,
an AGV evaluates its current status in terms of its position and battery level. The AGV that is best suited to fulfill the task,
based on its location as well as its available battery charge, accepts the task.
This project is conducted using two communication protocols: NDN and MQTT.


# Demonstrator settings
There are two Raspberry Pi AGVs (Automated Guided Vehicles) that take tasks from the task server which is in the ubuntu machine. To facilitate communication between the various components, the MQTT (Message Queuing Telemetry Transport) protocol is employed. The Fortiss IIoT Lab gateway, equipped with the Mosquitto broker, plays a crucial role in this aspect. The Mosquitto broker manages the exchange of messages between different entities, ensuring efficient and reliable communication between the task server and the AGVs. Additionally, the demonstrator incorporates the concept of Named Data Networking (NDN) for communication. This involves the use of the ’ndn-cxx’ library and NFD (NDN Forwarding Daemon) software.
