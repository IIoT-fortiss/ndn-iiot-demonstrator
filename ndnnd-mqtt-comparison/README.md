# NDN-IIOT fortiss Industrial IoT demonstrator
## Introduction
This is an implementation of the NDN-IIOT project. We consider a situation in a warehouse environment with client nodes (AGVs) with no movement. The server station is represented as Server (NDND producer); AGVx corresponds to a Consumer. The applications consider that the Server sends tasks to be served by available AGVs.The task server has been set on a Laptop with Ubuntu 20.04 and kernel 5.15.0-41-generic. The codes are saved in the file [**NDN**](https://git.fortiss.org/iiot/ndn-iiot-demonstrator/-/tree/chung-main-patch-67840/NDN)

To compare the performance between date-based and host-based communication, we also create the [**MQTT**](https://git.fortiss.org/iiot/ndn-iiot-demonstrator/-/tree/chung-main-patch-67840/MQTT). programs behave the same as NDN

The other two python files: [**Task_handler.py**](https://git.fortiss.org/iiot/ndn-iiot-demonstrator/-/blob/chung-main-patch-67840/task_handler.py) and [**Task_destination_list.py**](https://git.fortiss.org/iiot/ndn-iiot-demonstrator/-/blob/chung-main-patch-67840/task_destination_list.py) below are used for both MQTT and NDN implementation for generating tasks. 



## task_handler.py : 
This python file is used for sending the task to and recording the task status. The task is a destination server asks an AGV to go in the range between **(0,100)**

#### step1
If `READ_TASK_DESTINATION_FROM_FILE=True` the program will read the task list from *task_destination_list.py*. Otherwise, it will randomly generate a task list with the length of `num_task`.

#### step2 
In the function of `send_task()`, task_handler sends a task to a server via a UDP socket on the address of *(Localhost, 65432)* and waits for the answer from the server. 

#### step3
Once the server answers, `read_task_state()` will check if the task is taken. 
If `TASKSUCCEED` or `TASKSUCCEED_2`, record the time to completion and set the `task_next=True`, so the program will send the next task to the server.

#### step4 
After all the task has been sent, print the result in function `result()`

## task_destination_list.py: 
In this file, we predefined 5 task lists of the destination and save them in a dictionary called `task_list`. In this dictionary, there are 5 lists named `task_destination_500_0X`, which contained 500 random destinations in a list.

