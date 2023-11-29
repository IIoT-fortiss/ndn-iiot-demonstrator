# SPDX-FileCopyrightText: 2023 fortiss GmbH
# SPDX-License-Identifier: GPLv3.0
# SPDX-FileContributor: Wen-Yu Chung, fortiss


#include <ndn-cxx/face.hpp>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <ifaddrs.h>
#include <iostream>
#include <chrono>
#include <ndn-cxx/util/sha256.hpp>
#include <ndn-cxx/encoding/tlv.hpp>
#include <ndn-cxx/util/scheduler.hpp>
#include <boost/asio.hpp>
#include <sstream>
#include <cstdlib>
#include "nd-packet-format.h"
#include "nfdc-helpers.h"

using namespace ndn;
using namespace ndn::ndnd;
using namespace std;






class Options
{
public:
  Options()
    : m_prefix("/AGV01")
    , server_prefix("/ndn/nd")
   // , server_ip("192.168.1.226")
 	//, server_ip("10.0.25.51")
      , server_ip("10.0.33.18")
   //, server_ip("131.179.176.110")
  {
  }
public:
  ndn::Name m_prefix;
  ndn::Name server_prefix;
  string server_ip;
};


class NDNDClient{
public:
  NDNDClient(const Name& m_prefix, 
             const Name& server_prefix, 
             const string& server_ip)
    : m_prefix(m_prefix)
    , m_server_prefix(server_prefix)
  {
    m_scheduler = new Scheduler(m_face.getIoService());
    is_ready = false;
    setIP();
    m_port = htons(6363); // default
    inet_aton(server_ip.c_str(), &m_server_IP);

    // Bootstrap face and route to server
    std::string uri = "udp4://";
    uri += inet_ntoa(m_server_IP);
    uri += ':';
    uri += to_string(6363);
    addFace(uri, true);
  }

  // TODO: remove face on SIGINT, SIGTERM

  void registerRoute(const Name& route_name, int face_id,
                     int cost = 0, bool is_server_route = false) 
  {
    Interest interest = prepareRibRegisterInterest(route_name, face_id, m_keyChain, cost);
    m_face.expressInterest(
      interest,
      bind(&NDNDClient::onRegisterRouteDataReply, this, _1, _2, is_server_route),
      bind(&NDNDClient::onNack, this, _1, _2),
      bind(&NDNDClient::onTimeout, this, _1));
  }

  void onSubInterest(const Interest& subInterest)
  
  {
    // reply data with IP confirmation
    Buffer contentBuf;
    //for (int i = 0; i < sizeof(m_IP); i++) {
    //  contentBuf.push_back(*((uint8_t*)&m_IP + i));
    //}
    for(int i = 0; i  < sizeof(struct AGV_STATE); i++)
    {
        contentBuf.push_back(*((uint8_t*)&agv_state + i));
    }
    auto data = make_shared<Data>(subInterest.getName());
    if (contentBuf.size() > 0) {
      data->setContent(contentBuf.get<uint8_t>(), contentBuf.size());
    }
    else {
      return;
    }

    m_keyChain.sign(*data, security::SigningInfo(security::SigningInfo::SIGNER_TYPE_SHA256));
    // security::SigningInfo signInfo(security::SigningInfo::SIGNER_TYPE_ID, m_options.identity);
    // m_keyChain.sign(*m_data, signInfo);
    data->setFreshnessPeriod(time::milliseconds(4000));
    m_face.put(*data);
    //cout << "NDND (Client): Publishing Data: " << *data << endl;
  }

  void onTaskInterest(const Interest& TaskInterest)
  {
    // recoginze is type of task packet 
    Name name = TaskInterest.getName();
    cout<< "\n\n>>>>>>>>>New Task<<<<<<<<<"<< endl;
    // read the task destination
    auto location = reinterpret_cast<const TASK_LOCATION*>(TaskInterest.getApplicationParameters().value());
    cout << "moving to destination: " << location -> location << std::endl;
  
   
    if(busy){
        cout<< "busy now...forward the interest to other agv" << endl;
        if(other_agv.empty()){
            cout<< "no other AGVs" << endl;
        }
        else{
            uint8_t l = 100;
            uint8_t d = 0;
            AGV_STATE next_agv;
            for(auto it=other_agv.begin(); it!=other_agv.end(); it++){
                if(it->location > agv_state.location){
                    d = it->location - agv_state.location;
                }
                else{
                    d = agv_state.location - it->location;
                }    
                    
                if( d < l){
                    next_agv = *it;
                }        
            }
            cout<< "next_agv name is :" << next_agv.name; 
            Name name_next(next_agv.name);
            for(int i=1; i< (name.size()); i++){
                name_next.append(name.get(i));
            }
            cout<<" ,forward with interest: "<< name_next << endl; 
            //Interest interest(name_next);
            //interest.setInterestLifetime(5_s);
            //interest.setMustBeFresh(true);
            //interest.setNonce(4);
            //interest.setCanBePrefix(true);
            Interest interest = TaskInterest;
            interest.setName(name_next);
            m_face.expressInterest(interest,
                                   bind(&NDNDClient::onForwardData, this, _1, _2, name) , 
                                   bind(&NDNDClient::onNack, this, _1, _2),
                                   bind(&NDNDClient::onTimeout, this, _1));
            num_packet_task++;
            cout<< num_packet_task << " task related packets has been sent from this client" << endl; 
                

        }
    }    
    else
    {   
        
        // start the task 
        ChangeBusyState(true); 
        cout<< "[Task] stay busy for "<< abs(location->location - agv_state.location)*0.2<< "s"<< endl;
        //onTask(location->location);
        int l = location->location;
        m_scheduler->schedule(time::milliseconds(200), [this, l]{onTaskLocation(l);});
        onTaskBattery();
        
        
        // send the data packet back.
        name.append(m_prefix);
        Buffer contentBuf;
        cout<< "Return offer:"<< name <<endl;
        cout<< "battery:"<< int(agv_state.battery) << " location:" << int(agv_state.location) << endl;
        for(int i = 0; i  < sizeof(struct AGV_STATE); i++)
        {
            contentBuf.push_back(*((uint8_t*)&agv_state + i));
        }     
        auto data = make_shared<Data>(name);
        data->setContent(reinterpret_cast<const uint8_t*>(contentBuf.data()), contentBuf.size()); 
        m_keyChain.sign(*data, security::SigningInfo(security::SigningInfo::SIGNER_TYPE_SHA256));
        data->setFreshnessPeriod(time::milliseconds(4000));
        m_face.put(*data);
        num_packet_task++;
        cout<<"[Packet counter]" <<num_packet_task << " task related packets has been sent from this client" << endl;

     }    
  }	    

/** unused function 
void onTaskTakenInterest(const Interest& TaskInterest)
{
    Name name = TaskInterest.getName();
    cout<< "-------Task Taken-----"<<endl;
    cout<< name << endl;

    auto location = reinterpret_cast<const TASK_LOCATION*>(TaskInterest.getApplicationParameters().value());
    cout << "moving to " << location -> location << std::endl;
    ChangeBusyState(true); 
    cout<< "stay busy for "<< abs(location->location - agv_state.location)*0.2<< "s"<< endl;
    //onTask(location->location);
    int l = location->location;
    m_scheduler->schedule(time::milliseconds(200), [this, l]{onTaskLocation(l);});
    onTaskBattery();
}    
**/
void ChangeBusyState(bool state)
{   
    busy = state;
}

void onTaskBattery()
{
    if(agv_state.battery > 0)
    {
       if(busy == true){
          agv_state.battery--;
          m_scheduler->schedule(time::milliseconds(600), [this]{onTaskBattery();});
       }
    }    
}   

void onTaskLocation(int destination)    
{
    //if(agv_state.battery > 0)
    //{
    if ((agv_state.location < destination))
    {
        agv_state.location++;
        //agv_state.battery--;  
        m_scheduler->schedule(time::milliseconds(200), [this, destination]{onTaskLocation(destination);});
    }
    else if(agv_state.location >  destination) 
    {
        agv_state.location--;
        //agv_state.battery--; 
        m_scheduler->schedule(time::milliseconds(200), [this, destination]{onTaskLocation(destination);});
    }
    else if(agv_state.location == destination)
    {
        busy = false;
        cout<<"Task done"<< endl;
    }
    //}
    //else{
    //    busy = false;
    //    cout<< "bettry low" << endl;
    //}
}

void sendArrivalInterest()
  {
    if (!is_ready) {
      std::cout << "NDND (Client): not ready, try again" << std::endl;
      m_scheduler->schedule(time::seconds(1), [this] {
          sendArrivalInterest();
      });
      return;
    }
    Name name("/ndn/nd/arrival");
    name.append((uint8_t*)&m_IP, sizeof(m_IP)).append((uint8_t*)&m_port, sizeof(m_port));
    name.appendNumber(m_prefix.size()).append(m_prefix).appendTimestamp();

    Interest interest(name);
    interest.setInterestLifetime(30_s);
    interest.setMustBeFresh(true);
    interest.setNonce(4);
    interest.setCanBePrefix(false); 

    cout << "NDND (Client): Arrival Interest: " << interest << endl;

    m_face.expressInterest(interest, nullptr, bind(&NDNDClient::onNack, this, _1, _2), //no expectation
                           nullptr); //no expectation
  }

  void registerSubPrefix()
  {
    Name name(m_prefix);
    name.append("nd-info");
    m_face.setInterestFilter(InterestFilter(name), bind(&NDNDClient::onSubInterest, this, _2), nullptr);
    cout << "NDND (Client): Register Prefix: " << name << endl;
    
    Name name_task(m_prefix);
    name_task.append("task"); 
    m_face.setInterestFilter(InterestFilter(name_task), bind(&NDNDClient::onTaskInterest, this, _2), nullptr);
    cout << "NDND (Client): Register Prefix: " << name_task << endl;
    
    /*
    Name name_task_taken(m_prefix);
    name_task_taken.append("task-taken");
    m_face.setInterestFilter(InterestFilter(name_task_taken), bind(&NDNDClient::onTaskTakenInterest, this, _2), nullptr);
    cout << "NDND (Client): Register Prefix: " << name_task_taken << endl;
	*/	

  }


  void sendSubInterest()

  {
    // Wait for face to ND Server to be registered in NFD
    if (!is_ready)
      return;
    Name name("/ndn/nd");
    name.appendTimestamp();
    Interest interest(name);
    interest.setInterestLifetime(30_s);
    interest.setMustBeFresh(true);
    interest.setNonce(4);
    interest.setCanBePrefix(false);

    m_face.expressInterest(interest,
                           bind(&NDNDClient::onSubData, this, _1, _2),
                           bind(&NDNDClient::onNack, this, _1, _2),
                           bind(&NDNDClient::onTimeout, this, _1));
  }

// private:
void onForwardData(const Interest& interest, const Data& data, const Name& name)
{
    cout<< "forward interest back: " << name << endl; 
    Data newdata = data;   
    newdata.setName(name);
    //data.setFreshnessPeriod(time::milliseconds(4000));
    m_face.put(newdata);   
    num_packet_task++;
    cout<< num_packet_task << " task related packets has been sent from this client" << endl; 

}  
void onSubData(const Interest& interest, const Data& data)
  {
    std::cout << data << std::endl;

    size_t dataSize = data.getContent().value_size();
    auto pResult = reinterpret_cast<const RESULT*>(data.getContent().value());
    int iNo = 1;
    Name name;

    while((uint8_t*)pResult < data.getContent().value() + dataSize){
      m_len = sizeof(RESULT);
      printf("\n\n-----%2d-----\n", iNo);
      printf("IP: %s\n", inet_ntoa(*(in_addr*)(pResult->IpAddr)));
      string ip = inet_ntoa(*(in_addr*)(pResult->IpAddr));      
      std::stringstream ss;
      ss << "udp4://" << inet_ntoa(*(in_addr*)(pResult->IpAddr)) << ':' << ntohs(pResult->Port);
      printf("Port: %hu\n", ntohs(pResult->Port));
      uint8_t battery = pResult->Battery;
      uint8_t location = pResult->Location;
      cout << "Battery: " << int(pResult->Battery) << endl;
      cout << "Location: " << int(pResult->Location) << endl;
      
      auto result = Block::fromBuffer(pResult->NamePrefix, data.getContent().value() + dataSize - pResult->NamePrefix);
      name.wireDecode(std::get<1>(result));
      printf("Name Prefix: %s\n", name.toUri().c_str());
      m_len += std::get<1>(result).size();

      pResult = reinterpret_cast<const RESULT*>(((uint8_t*)pResult) + m_len);
      iNo ++;
      m_uri_to_prefix[ss.str()] = name.toUri();
      cout << "URI: " << ss.str() << endl;

      // Do not register route to myself
      if((ip == inet_ntoa(m_IP))){
        cout << "My IP address returned" << endl;
        continue;

      }
      // Update inform of other AGVs
      else{
          auto it = other_agv.begin();
          while(1){
              if(it == other_agv.end()){
                  AGV_STATE agv;
                  agv.battery = battery;
                  agv.location = location;
                  memcpy(agv.name, name.toUri().c_str(), sizeof(agv.name));
                  other_agv.push_back(agv);
                  addFace(ss.str());
                  setStrategy(name.toUri(), BEST_ROUTE);
                  break;  
              }
              else if (strcmp(name.toUri().c_str(),it->name)== 0) {
                  it->battery = battery;
                  it->location = location;
                  break;  
              }
              it++;
          }
      } 
          

      //addFace(ss.str());
      //setStrategy(name.toUri(), BEST_ROUTE);  
    }
  }

  void onNack(const Interest& interest, const lp::Nack& nack)
  {
    std::cout << "received Nack with reason " << nack.getReason()
              << " for interest " << interest << std::endl;
  }

  void onTimeout(const Interest& interest)
  {
    std::cout << "Timeout " << interest << std::endl;
  }

  void onRegisterRouteDataReply(const Interest& interest, const Data& data,
                                bool is_server_route)
  {
    Block response_block = data.getContent().blockFromValue();
    response_block.parse();

    std::cout << response_block << std::endl;

    Block status_code_block = response_block.get(STATUS_CODE);
    Block status_text_block = response_block.get(STATUS_TEXT);
    short response_code = readNonNegativeIntegerAs<int>(status_code_block);
    char response_text[1000] = {0};
    memcpy(response_text, status_text_block.value(), status_text_block.value_size());

    if (response_code == OK) {

      Block control_params = response_block.get(CONTROL_PARAMETERS);
      control_params.parse();

      Block name_block = control_params.get(ndn::tlv::Name);
      Name route_name(name_block);
      Block face_id_block = control_params.get(FACE_ID);
      int face_id = readNonNegativeIntegerAs<int>(face_id_block);
      Block origin_block = control_params.get(ORIGIN);
      int origin = readNonNegativeIntegerAs<int>(origin_block);
      Block route_cost_block = control_params.get(COST);
      int route_cost = readNonNegativeIntegerAs<int>(route_cost_block);
      Block flags_block = control_params.get(FLAGS);
      int flags = readNonNegativeIntegerAs<int>(flags_block);

      std::cout << "\nRegistration of route succeeded:" << std::endl;
      std::cout << "Status text: " << response_text << std::endl;

      std::cout << "Route name: " << route_name.toUri() << std::endl;
      std::cout << "Face id: " << face_id << std::endl;
      std::cout << "Origin: " << origin << std::endl;
      std::cout << "Route cost: " << route_cost << std::endl;
      std::cout << "Flags: " << flags << std::endl;

      if (is_server_route) {
        is_ready = true;
        std::cout << "NDND (Client): Bootstrap succeeded\n";
      }

      is_ready = true;
    }
    else {
      std::cout << "\nRegistration of route failed." << std::endl;
      std::cout << "Status text: " << response_text << std::endl;
    }
  }

  void onAddFaceDataReply(const Interest& interest, const Data& data,
                          const string& uri, bool is_server_face) 
  {
    short response_code;
    char response_text[1000] = {0};
    char buf[1000]           = {0};   // For parsing
    int face_id;                      // Store faceid for deletion of face
    Block response_block = data.getContent().blockFromValue();
    response_block.parse();

    Block status_code_block = response_block.get(STATUS_CODE);
    Block status_text_block = response_block.get(STATUS_TEXT);
    response_code = readNonNegativeIntegerAs<int>(status_code_block);
    memcpy(response_text, status_text_block.value(), status_text_block.value_size());

    // Get FaceId for future removal of the face
    if (response_code == OK || response_code == FACE_EXISTS) {
      Block status_parameter_block =  response_block.get(CONTROL_PARAMETERS);
      status_parameter_block.parse();
      Block face_id_block = status_parameter_block.get(FACE_ID);
      face_id = readNonNegativeIntegerAs<int>(face_id_block);
      std::cout << response_code << " " << response_text << ": Added Face (FaceId: "
                << face_id << "): " << uri << std::endl;

      auto it = m_uri_to_prefix.find(uri);
      if (is_server_face) {
        registerRoute(Name("/ndn/nd"), face_id, 10, is_server_face);
        m_server_faceid = face_id;
      }
      else if (it != m_uri_to_prefix.end()) {
        registerRoute(it->second, face_id, 0, is_server_face);
        registerRoute(it->second, m_server_faceid, 10, is_server_face);
      }
      else {
	      std::cerr << "Failed to find prefix for uri " << uri << std::endl;
      }

    }
    else {
      std::cout << "\nCreation of face failed." << std::endl;
      std::cout << "Status text: " << response_text << std::endl;
    }
  }

  void onDestroyFaceDataReply(const Interest& interest, const Data& data) 
  {
    short response_code;
    char response_text[1000] = {0};
    char buf[1000]           = {0};   // For parsing
    int face_id;
    Block response_block = data.getContent().blockFromValue();
    response_block.parse();

    Block status_code_block =       response_block.get(STATUS_CODE);
    Block status_text_block =       response_block.get(STATUS_TEXT);
    Block status_parameter_block =  response_block.get(CONTROL_PARAMETERS);
    memcpy(buf, status_code_block.value(), status_code_block.value_size());
    response_code = *(short *)buf;
    memcpy(response_text, status_text_block.value(), status_text_block.value_size());

    status_parameter_block.parse();
    Block face_id_block = status_parameter_block.get(FACE_ID);
    memset(buf, 0, sizeof(buf));
    memcpy(buf, face_id_block.value(), face_id_block.value_size());
    face_id = ntohs(*(int *)buf);

    std::cout << response_code << " " << response_text << ": Destroyed Face (FaceId: "
              << face_id << ")" << std::endl;
  }

  void addFace(const string& uri, bool is_server_face = false) 
  {
    printf("NDND (Client): Adding face: %s\n", uri.c_str());
    Interest interest = prepareFaceCreationInterest(uri, m_keyChain);
    m_face.expressInterest(
      interest,
      bind(&NDNDClient::onAddFaceDataReply, this, _1, _2, uri, is_server_face),
      bind(&NDNDClient::onNack, this, _1, _2),
      bind(&NDNDClient::onTimeout, this, _1));
  }

  void destroyFace(int face_id) 
  {
    Interest interest = prepareFaceDestroyInterest(face_id, m_keyChain);
    m_face.expressInterest(
      interest,
      bind(&NDNDClient::onDestroyFaceDataReply, this, _1, _2),
      bind(&NDNDClient::onNack, this, _1, _2),
      bind(&NDNDClient::onTimeout, this, _1));
  }

  void onSetStrategyDataReply(const Interest& interest, const Data& data) 
  {
    Block response_block = data.getContent().blockFromValue();
    response_block.parse();
    int responseCode = readNonNegativeIntegerAs<int>(response_block.get(STATUS_CODE));
    std::string responseTxt = readString(response_block.get(STATUS_TEXT));

    if (responseCode == OK) {
      Block status_parameter_block = response_block.get(CONTROL_PARAMETERS);
      status_parameter_block.parse();
      std::cout << "\nSet strategy succeeded." << std::endl;
    } else {
      std::cout << "\nSet strategy failed." << std::endl;
      std::cout << "Status text: " << responseTxt << std::endl;
    }
  }

  void setStrategy(const string& uri, const string& strategy) 
  {
    Interest interest = prepareStrategySetInterest(uri, strategy, m_keyChain);
    m_face.expressInterest(
      interest,
      bind(&NDNDClient::onSetStrategyDataReply, this, _1, _2),
      bind(&NDNDClient::onNack, this, _1, _2),
      bind(&NDNDClient::onTimeout, this, _1));
  }

  void setIP() 
  {
    struct ifaddrs *ifaddr, *ifa;
    int family, s;
    char host[NI_MAXHOST];
    char netmask[NI_MAXHOST];
    if (getifaddrs(&ifaddr) == -1) {
        perror("getifaddrs");
        exit(EXIT_FAILURE);
    }

    for (ifa = ifaddr; ifa != NULL; ifa = ifa->ifa_next) {
      if (ifa->ifa_addr == NULL)
        continue;

      s=getnameinfo(ifa->ifa_addr,sizeof(struct sockaddr_in),host, NI_MAXHOST, NULL, 0, NI_NUMERICHOST);
      s=getnameinfo(ifa->ifa_netmask,sizeof(struct sockaddr_in),netmask, NI_MAXHOST, NULL, 0, NI_NUMERICHOST);

      if (ifa->ifa_addr->sa_family==AF_INET) {
        if (s != 0) {
          printf("getnameinfo() failed: %s\n", gai_strerror(s));
          exit(EXIT_FAILURE);
        }
        if (ifa->ifa_name[0] == 'l' && ifa->ifa_name[1] == 'o')   // Loopback
          continue;
        printf("\tInterface : <%s>\n", ifa->ifa_name);
        printf("\t  Address : <%s>\n", host);
        inet_aton(host, &m_IP);
        inet_aton(netmask, &m_submask);
        memcpy(agv_state.ip, &m_IP, sizeof(m_IP.s_addr));
        break;
      }
    }
    freeifaddrs(ifaddr);
  }

public:
  bool is_ready = false;    // Ready after creating face and route to ND server
  Face m_face;
  KeyChain m_keyChain;
  Name m_prefix;
  Name m_server_prefix;
  in_addr m_IP;
  in_addr m_submask;
  Scheduler *m_scheduler;
  in_addr m_server_IP;
  int m_server_faceid;
  uint16_t m_port;
  uint8_t m_buffer[4096];
  size_t m_len;
  struct AGV_STATE agv_state;
  std::map<std::string, std::string> m_uri_to_prefix;
  bool busy = false;
  list<AGV_STATE> other_agv;
  int num_packet_task = 0 ;
 
};


class Program
{
public:
  explicit Program(const Options& options)
    : m_options(options)
  {
    // Init client
    m_client = new NDNDClient(m_options.m_prefix,
                              m_options.server_prefix, 
                              m_options.server_ip);

    strcpy (m_client->agv_state.name,"/AGV01");
    m_client->agv_state.battery = 100;
    m_client->agv_state.location = 0;
    m_scheduler = new Scheduler(m_client->m_face.getIoService());
    m_client->registerSubPrefix();
    m_client->sendArrivalInterest();
    loop();
  }

  void loop() {
    m_client->sendSubInterest();
    m_scheduler->schedule(time::seconds(20), [this] {
      loop();
    });
  }

  ~Program() {
    delete m_client;
    delete m_scheduler;
  }
  NDNDClient *m_client;

private:
  const Options m_options;
  Scheduler *m_scheduler;
  boost::asio::io_service m_io_service;
};


int
main(int argc, char** argv)
{
  Options opt;
  Program program(opt);
  program.m_client->m_face.processEvents();
}
