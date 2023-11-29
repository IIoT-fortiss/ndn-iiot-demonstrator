# SPDX-FileCopyrightText: 2023 fortiss GmbH
# SPDX-License-Identifier: GPLv3.0 
# SPDX-FileContributor: Parth Anand, fortiss


import socket
import time
from paho.mqtt import client as mqtt_client
import json
import threading


class AgvInfo:
    def __init__(self, name, battery, location):
        self.name = ""
        self.battery = 0
        self.location = 0


broker = '10.0.33.39'
port = 1883
topics = [("AGV-info", 0), ("task-taken", 0)]
agv_list = {}
timeout = 10
pending_task = {}

# generate client ID with pub prefix randomly
client_id = "Task Server"
username = 'iiotlabadmin'
password = 'iiotlabadmin'

# Initialize global counters
msg_published_count = 0
msg_received_count = 0
def connect_mqtt() -> mqtt_client:
    def on_connect(client, userdata, flags, rc):
        if rc == 0:
            print("Connected to MQTT Broker!")
        else:
            print("Failed to connect, return code %d\n", rc)

    client = mqtt_client.Client(client_id)
    client.username_pw_set(username, password)
    client.on_connect = on_connect
    client.connect(broker, port)
    return client


def subscribe_agv_info(client: mqtt_client):
    def on_message(client, userdata, msg):
        global msg_received_count
        msg_received_count += 1
        print("\033[31m"+f"Received message(AGV-info/task-taken), total messages received: {msg_received_count}"+ "\033[0m")
        if msg.topic == "AGV-info":
            name, battery, location = msg.payload.decode().split(",")
            print(f"\n[AGV UPDATE] {name}: Battery: {battery}, Location: {location}")
            agv_list[name] = (int(battery), int(location))
        elif msg.topic == "task-taken":
            taskid, agv_name = msg.payload.decode().split(",")
            print(f"{agv_name} is available for task {taskid}")
            pending_task[taskid] = agv_name

    client.subscribe(topics)
    client.on_message = on_message


def publish_agv_list(client):
    global msg_published_count
    while True:
        if agv_list:
            topic = "agv-list"
            msg = json.dumps(agv_list)
            # publish to task-taken to the corresponding agv
            client.publish(topic, payload=msg.encode())
            msg_published_count += 1
            print("\033[31m"+f"Published AGV-list, total messages published: {msg_published_count}"+"\033[0m")
            #print("publish AGV-info")
        time.sleep(20)


def run():
    global msg_published_count
    global msg_received_count
    client = connect_mqtt()
    subscribe_agv_info(client)
    client.loop_start()
    thread = threading.Thread(target=publish_agv_list, args=(client,))
    thread.start()

    # internal address to the task handler
    HOST = "127.0.0.1"
    PORT = 65431

    # create a socket to listen to task handler under UDP
    with socket.socket(family=socket.AF_INET, type=socket.SOCK_DGRAM) as s:
        s.bind((HOST, PORT))
        # waiting for the new task
        while True:
            # new task arrives
            bytesAddressPair = s.recvfrom(1024)
            message = bytesAddressPair[0]
            address = bytesAddressPair[1]
            smallest_dist = 101
            best_agv = None

            # check if there is agv in the network
            if agv_list:
                taskid, dest = message.decode().split("/")
                print(f"\n\n----- New Task: {taskid}, destination: {dest} -----")

                # find the best candidate in the list
                for agv in agv_list:
                    battery, location = agv_list[agv]
                    dist = abs(location - int(dest))
                    print(f"[debug]: {agv}, Battery:{battery}, Location:{location}")
                    # if (battery > 10) and ((battery - int(dist) / 3.0) > 0):
                    if dist < smallest_dist:
                        best_agv = agv
                        smallest_dist = dist

                # there is agv on the list to take the test
                if best_agv is not None:

                    # send the request to see if the agv is available
                    print(f"Send the task to the best agv : {best_agv} ")
                    topic = best_agv + "/task"
                    msg = taskid + "," + dest + ", " + str(1)
                    send_time = time.time()
                    pending_task[taskid] = None

                    # publish to task-taken to the corresponding agv
                    client.publish(topic, payload=msg.encode())
                    msg_published_count += 1
                    print("\033[31m"+f"Published message(AGV1/task or AGV2/task), total messages published: {msg_published_count}"+"\033[0m")

                    # listening till time out
                    while (time.time() - send_time) < timeout:
                        # if any agv answers, send the task and leave the timeout
                        if pending_task[taskid] is not None:
                            print(f"Task is taken by {pending_task[taskid]}, Latency: {time.time() - send_time}")
                            if best_agv == pending_task[taskid]:
                                s.sendto(str.encode("1/" + pending_task[taskid]), address)
                            else:
                                s.sendto(str.encode("2/" + pending_task[taskid]), address)
                            break
                        time.sleep(0.00001)

                    # time out and no agv answers
                    if pending_task[taskid] is None:
                        print(f"Timeout")
                        s.sendto(str.encode("5"), address)

                    # delete it on the pending task list
                    pending_task.pop(taskid)

                else:
                    s.sendto(str.encode("0"), address)

            # no agv in the network
            else:
                s.sendto(str.encode("0"), address)

        time.sleep(1)

