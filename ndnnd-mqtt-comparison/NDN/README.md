
NDN Server and Client
===

prerequisite
---
### ndn-cxx
Install ndn-cxx: https://named-data.net/doc/ndn-cxx/current/INSTALL.html
commit id: `21ee89904fc0d85b1e4525f2d6aafdb4cb958a3b`

### NFD
Install NFD: https://named-data.net/doc/NFD/current/INSTALL.html

### NDND
This project is an extension of the NDND project: https://github.com/Zhiyi-Zhang/NDND  

### How to start 
1. start NFD 
    ```bash
    nfd-start
    ```
    
2. start server
    ```bash
    make
    ./server
    ```
    Register to the prefix of `ndn/nd` and wait for arrival interest.
3. start client 
    set server IP in **nd-client.cpp**
    ```cpp showLineNumbers
    server_ip("10.0.33.18")
    ```
    ```bash
    make
    ./client
    ```
    Send arrival interest to server. The server will then create a face to the client. 
4. start task handler
    ```bash
    python3 task_handler.py
    ```
    When a new task arrives at the server, in `NDServer::TaskHandler()` , the server will choose an AGV to send a task as an interest packet `<AGVOO>/task/<taskID>/<timestamp>`
    - `NDServer::onTaskData()`: any agv answers the interest with data packet 
    - `NDServer::onTaskTimeout`: no agvs answer 
    - `NDServer::onTaskTimeout`: return **NACK**
    
    When an AGV receives a task interest in `onTaskInterest()`, client will answer if it's available. If the AGV is not available, it will pick another AGV and create an new interest with another AGV's name `<AGVXX>/task/<taskID>/<timestamp>`. If the other AGV is available it will answer with a datapacket to the first AGV. The AGV will forward the data packet to the original interest from the server.
### Task Transmission
![](https://i.imgur.com/kYCW6qx.png)

### Code block
![](https://i.imgur.com/mJx4hmJ.png)

