# Steps to use MQTT for warehouse problem:
===

### Paho-mqtt

Both server and client are built with python paho-mqtt library.
To install it, use the command below
```bash
pip install paho-mqtt
```


### Steps to to start

1. start the server.

    ```bash
    python3 server.py
    ```
    The server first connects to the broker and subscribes to the topics `AGV-info` and `task-taken`. The server will also create a UDP socket at address *(localhost,65431)* listening to new tasks from task_handler.
    
2. start the both AGVs. 
    ```bash
    python3 agv1.py
    ```
    ```bash
    python3 agv2.py
    ```
    The AGVs first connects to the broker and subscribes to the topics `agv-list` and `<agvID>/task`. In the function `run()`, a client periodically sends the current battery and location to the topic`AGV-info`.
    
    The server will start to receive updates from the AGVs create the agv-list on the server and start to publish it back to the topic `agv-list`. The AGV can know the information of other AGVs from `agv-list`
3. start the task handler after AGVs get the mesage from server telling about current AGVs in the network. Mesage will be like this: "Current AGV in the network{'AGV02’:[100,0],'AGV01':[100,0]}"

    ```bash
    python3 task_handler.py
    ```
   The server starts to receive a new task from task_handler. The server will pick an AGV from the agv-list based on their battery state and location and send the task to the topic of the corresponding agv `<clientID>/task`.
   
   If an AGV received the task and can take it. It will send a confirmation message to the topic `task-taken`. If the AGV is busy, pick another AGV in the list and send it to topic `<another_AGVID/task>`
   
