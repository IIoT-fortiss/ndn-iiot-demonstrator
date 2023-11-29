MQTT server and client
===

### Paho-mqtt

Both server and client are built with python paho-mqtt library.
To install it, use the command below
```bash
pip install paho-mqtt
```


### How to start

1. start the server.

    ```bash
    python3 server.py
    ```
    The server first connects to the broker and subscribes to the topics `AGV-info` and `task-taken`. The server will also create a UDP socket at address *(localhost,65431)* listening to new tasks from task_handler.
    
2. start the client. 
    ```bash
    python3 client.py
    ```
    The client first connects to the broker and subscribes to the topics `agv-list` and `<clientID>/task`. In the function `run()`, a client periodically sends the current battery and location to the topic`AGV-info`.
    
    The server will start to receive updates from the client create the agv-list on the server and start to publish it back to the topic `agv-list`. The clients can know the information of other clients from `agv-list`
3. start 

    ```bash
    python3 task_handler.py
    ```
   The server starts to receive a new task from task_handler. The server will pick an AGV from the agv-list based on their battery state and location and send the task to the topic of the corresponding agv `<clientID>/task`.
   
   If an AGV received the task and can take it. It will send a confirmation message to the topic `task-taken`. If the AGV is busy, pick another AGV in the list and send it to topic `<another_clientID/task>`
   
   
### Task Transmission
![](https://i.imgur.com/J8HBCoH.png)

### Code Block
![](https://i.imgur.com/TdwhP5c.png)


