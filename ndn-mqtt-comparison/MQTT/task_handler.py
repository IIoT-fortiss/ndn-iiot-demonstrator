# SPDX-FileCopyrightText: 2023 fortiss GmbH
# SPDX-License-Identifier: GPLv3.0 
# SPDX-FileContributor: Parth Anand, fortiss
# SPDX-FileContributor: Wen-Yu Chung, fortiss


import socket
import random
import time
import task_destination_list
import numpy as np
NOAGV = 0
TASKSUCCEED = 1
TASKSUCCEED_R = 2
TASKFAILED = 3
TASKREPEATED = 4
TASKTIMEOUT = 5
READ_TASK_DESTINATION_FROM_FILE = True
NETWORK = "MQTT"


class Task:
    forward_num: int

    def __init__(self, id, destination, old_id=None):
        self.id = id
        self.destination = destination
        self.client_taken = None
        self.state = 0  # 0 = ON PROCESS, 1 = SUCCEED, 2 = fail
        self.old_id = old_id
        self.send_time = 0
        self.latency = 0
        self.forward_num = 0


class Result:
    def __init__(self):
        self.latency_type_1 = []
        self.latency_type_2 = []


class TaskHandler:
    def __init__(self):

        self.num_task = 10
        self.task = []
        self.HOST = "127.0.0.1"  # Standard loopback interface address (localhost)
        self.PORT = 65432  # Port to listen on (non-privileged ports are > 1023)

        self.Server_Port = 65431
        self.current_taskID = 0
        self.task_process_time = 0

    def read_task_state(self, ans, t):
        t.state = int(ans[0])
        print(ans)
        task_next = False
        if t.state == NOAGV:
            print("There is no AGV, wait for 10s and send the same task again")
            time.sleep(5)

        elif t.state == TASKSUCCEED:
            t.latency = time.time() - t.send_time
            _, t.client_taken = ans.split("/")
            t.forward_num = 1
            print(f"Task {t.id} Succeeded, taken by {t.client_taken}, latency {t.latency}")
            task_next = True
            random_integer = random.randint(1, 10)
            print('task will be sent after: ')
            print(random_integer)
        
            time.sleep(random_integer)
            #time.sleep(1)

        elif t.state == TASKSUCCEED_R:
            t.latency = time.time() - t.send_time
            _, t.client_taken = ans.split("/")
            print(f"Task {t.id} Succeeded, taken by {t.client_taken}, latency {t.latency}")
            t.forward_num = 2
            task_next = True
            random_integer = random.randint(1, 10)
            print('task will be sent after: ')
            print(random_integer)
        
            time.sleep(random_integer)
            #time.sleep(1)

        elif t.state == TASKFAILED:
            print(f"Task {t.id} failed")
            task_next = False
            time.sleep(1)

        elif t.state == TASKREPEATED:
            print(f"Task {t.id} repeated")
            task_next = True
            time.sleep(1)

        elif t.state == TASKTIMEOUT:
            print(f"Task {t.id} timeout")
            task_next = False
            time.sleep(1)

        print("-----------------------------------------------------------------------------")
        return task_next

    def send_task(self):
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
            s.bind((self.HOST, self.PORT))
            self.task_process_time = time.time()
            print("Start sending task to the server...")
            task_id_now = 0
            while task_id_now < len(self.task):
                # send the task to the server
                t = self.task[task_id_now]
                t.send_time = time.time()  # record send time
                data = f"{t.id}/{t.destination}"
                s.sendto(data.encode(), ("127.0.0.1", self.Server_Port))
                print(f'task {t.id} is sent, ask an AGV to go to location {t.destination}')
                # wait for the server  to answer
                answer, __ = s.recvfrom(128)
                # if task is taken by AGV, read the next task
                if self.read_task_state(answer.decode(), t):
                    task_id_now = task_id_now + 1

    def result(self, task_list_name, save_file=False):
        self.task_process_time = time.time() - self.task_process_time
        print(f'\n\nList: {task_list_name}')
        print(f"All the tasks have been taken...total process time {self.task_process_time}")
        result = Result()
        if save_file:
            path = NETWORK + "_" + task_list_name
            textfile = open(path, "w")
            for element in self.task:
                textfile.write(f'{element.id},{element.client_taken},{element.forward_num},{element.latency} \n')
            textfile.close()
        for t in self.task:
            if t.forward_num == 1:
                result.latency_type_1.append(t.latency)
            elif t.forward_num == 2:
                result.latency_type_2.append(t.latency)
        latency_total = sum(result.latency_type_1) + sum(result.latency_type_2)

        print(f'total latency : {(latency_total / len(self.task)):.4f}s')
        if result.latency_type_1:
            print(f'-----Type 1------')
            print(f'Number of the packets: {len(result.latency_type_1)}')
            print(f'latency: {(sum(result.latency_type_1) / len(result.latency_type_1)):.4f}s   '
                  f'max:{max(result.latency_type_1):.4f}s    '
                  f'min:{min(result.latency_type_1):.4f}s    '
                  f'std:{(np.std(result.latency_type_1)):.4f}s')
        if result.latency_type_2:
            print(f'-----Type 2------')
            print(f'Number of the packets: {(len(result.latency_type_2))}   ')
            print(f'latency: {(sum(result.latency_type_2) / len(result.latency_type_2)):.4f}s   '
                  f'max:{max(result.latency_type_2):.4f}s    '
                  f'min:{min(result.latency_type_2):.4f}s    '
                  f'std:{(np.std(result.latency_type_2)):.4f}s')

    def run(self):
        print("\n\n\n----------------------------------------------------------------------------")
        if READ_TASK_DESTINATION_FROM_FILE:
            for task_list_name in task_destination_list.task_list:
                print("Read the predefined task from the file...")
                dest_list = task_destination_list.task_list[task_list_name][0:10]
                for _ in range(0, len(dest_list)):
                    t = Task(_ + 100, dest_list[_])
                    self.task.append(t)
                    print(f'Task: {t.id}, Destination {t.destination}')
                print("----------------------------------------------------------------------------")
                self.send_task()
                self.result(task_list_name, True)
                time.sleep(1)
                self.task.clear()

        else:
            print(f'Generate {self.num_task} tasks....')
            task_list_name = f'Random_{self.num_task}_{int(time.time())}'
            for _ in range(200, self.num_task + 200):
                t = Task(_, random.randint(0, 100))
                self.task.append(t)
                print(f'Task: {t.id}, Destination {t.destination}')
            print("----------------------------------------------------------------------------")
            self.send_task()
            self.result(task_list_name, True)


def main():
    Task = TaskHandler()
    Task.run()
