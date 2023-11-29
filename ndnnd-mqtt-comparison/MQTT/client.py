import socket
import threading
import time
from paho.mqtt import client as mqtt_client
from threading import Thread
import logging
import json

username = 'iiotlabadmin'
password = 'iiotlabadmin'
broker = '10.0.33.39'
port = 1883


class Client():
    def __init__(self):
        # generate client ID with pub prefix randomly
        self.client_id = "AGV01"
        self.busy = False
        self.battery = 100
        self.location = 0
        self.topic_agv_list = "agv-list"
        self.topic_task = self.client_id + "/task"
        self.topics = [(self.topic_agv_list, 0), (self.topic_task, 0)]
        self.agv_list = None

    def connect_mqtt(self) -> mqtt_client:
        def on_connect(client, userdata, flags, rc):
            if rc == 0:
                print("Connected to MQTT Broker!")
            else:
                print("Failed to connect, return code %d\n", rc)

        client = mqtt_client.Client(self.client_id)
        client.username_pw_set(username, password)
        client.on_connect = on_connect
        client.connect(broker, port)
        return client

    # todo :: on task needs to be down with thread
    def OnTaskDestination(self, destination):
        self.busy = True
        print(f"Stay busy for {abs((self.location - destination) * 0.2)}")
        time.sleep(0.2)
        while True:
            if self.location < destination:
                self.location = self.location + 1
                time.sleep(0.2)
            elif self.location > destination:
                self.location = self.location - 1
                time.sleep(0.2)
            elif self.location == destination:
                self.busy = False
                print("task done")
                break

    def OnTaskBattery(self):
        while self.busy:
            self.battery = self.battery - 1
            time.sleep(0.3)

    def subscribe(self, client: mqtt_client):
        def on_message(client, userdata, msg):

            # Task taken confirmation
            if msg.topic == self.topic_task:
                taskid, dest, forward_time = msg.payload.decode().split(",")
                print("\n\n=============New Task=============")
                print(f"Taskid: {taskid}, Destination:{dest}")
                if not self.busy:
                    msg = taskid + "," + self.client_id
                    client.publish("task-taken", msg.encode())
                    print(f"Task {taskid} is taken, going to the destination {dest}")
                    thread = threading.Thread(target=self.OnTaskDestination, args=(int(dest),))
                    thread.start()
                    thread = threading.Thread(target=self.OnTaskBattery)
                    thread.start()
                else:
                    print("New Task but the AGV is busy...Send it to other AGV in the list")
                    smallest_dist = 100
                    best_agv = None
                    if self.agv_list and (int(forward_time) <= (len(self.agv_list)-1)):
                        for agv in self.agv_list:
                            if agv != self.client_id:
                                battery, location = self.agv_list[agv]
                                dist = abs(location - int(dest))
                                #if (battery > 10) and ((battery - int(dist) / 3.0) > 0):
                                if dist < smallest_dist:
                                    best_agv = agv
                                    smallest_dist = dist
                                #print(best_agv)
                        if best_agv:
                            print(f"forward the task to {best_agv}")
                            msg = taskid + ", " + dest+ "," +  str(int(forward_time)+1)
                            topic = best_agv + "/task" 
                            client.publish(topic, msg.encode())
                        else:
                            print("no AGV in the list")
                print("==================================\n")
            # AGV-list
            elif msg.topic == self.topic_agv_list:
                self.agv_list = json.loads(msg.payload.decode())
                print(f"\n\nCurrent AGV in the network {self.agv_list}")
                # print(self.agv_list)

        client.subscribe(self.topics)
        client.on_message = on_message

    def run(self):
        client = self.connect_mqtt()
        self.subscribe(client)
        client.loop_start()

        while True:
            msg = self.client_id + "," + str(self.battery) + "," + str(self.location)
            client.publish("AGV-info", msg.encode())
            time.sleep(10)


if __name__ == '__main__':
    client = Client()
    client.run()

