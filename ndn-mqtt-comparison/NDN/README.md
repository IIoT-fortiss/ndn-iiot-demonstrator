NDN Server and Client
===

prerequisite
---
### ndn-cxx
Install ndn-cxx: https://named-data.net/doc/ndn-cxx/current/INSTALL.html with examples(build with examples)
commit id: `21ee89904fc0d85b1e4525f2d6aafdb4cb958a3b`

### NFD
Install NFD: https://named-data.net/doc/NFD/current/INSTALL.html
commit id: 5006c1d6
date: Thu Feb 17 16:07:18 2022


### How to start 
1. start NFD on server and AGVs
    ```bash
    nfd-start
    ```
    
2. On server: 
    ```bash
    nfdc face create tcp://10.0.33.52
    nfdc face create tcp://10.0.33.51
    nfdc route add /Task/AGV02 tcp://10.0.33.51
    nfdc route add /Task/AGV01 tcp://10.0.33.52
    ```
   These commands tell nfd that if interest with these names come send them to these ip addresses 10.0.33.52 and 10.0.33.51, which are ip addresses of AGV01 and AGV02 respectively.

3. On agv02:

    ```bash
    nfdc face create tcp://10.0.33.52
    nfdc route add /AGV/01/state tcp://10.0.33.52
    ```

4. On agv01:

    ```bash
    nfdc face create tcp://10.0.33.51
    nfdc route add /AGV/02/state tcp://10.0.33.51
    ```    
   

5. start server
    ```bash
    make
    ./server
    ```
6. start AGVs

   Example folder is created after you install ndn-cxx with examples. In that example folder store the agv files then again install with waf
    ```bash
    ./waf configure
    ./waf
    sudo ./waf install
    sudo ldconfig
    ./agv01
    ./agv02
    ```
     
7. start task handler
    ```bash
    python3 task_handler.py
    ```

Note: agv01_notbusy.cpp and agv02_notbusy.cpp is for the situation when no agv is busy and both are available, while agv01.cpp and agv02.cpp is for the situation when an agv can be busy.
