// AUTHOR: Zhiyi Zhang
// EMAIL: zhiyi@cs.ucla.edu
// License: LGPL v3.0

#include "server-daemon.hpp"
#include "nfdc-helpers.h"
#include "nd-packet-format.h"
#include <chrono>
#include <iostream>
#include <algorithm>
#include <string>
#include <vector>
#include <sstream>
#include <string>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>



//define for the task state
const int ON_PROGRESS = 0;
const int SUCCEED = 1;
const int FAIL = 2;


namespace ndn {
namespace ndnd {

static std::string
getFaceUri(const DBEntry& entry)
{
  std::string result = "udp4://";
  result += inet_ntoa(*(in_addr*)(entry.ip));
  result += ':';
  result += std::to_string(htons(entry.port));
  return result;
}

DBEntry&
NDServer::findEntry(const Name& name)
{
  for (auto it = m_db.begin(); it != m_db.end();) {
    bool is_Prefix = it->prefix.isPrefixOf(name);
    if (is_Prefix) {
      return *it;
    }
    ++it;
  }
}


void
DeleteTask(Task* t)
{
	delete t;
}

Task::Task( int t_id, int dest)
 : Task_id(t_id), destination(dest), state(ON_PROGRESS)
{
    std::cout << "\n\n====== Task: " << t_id << "   Destination : "<< dest <<  " =======" <<std::endl;
}

void
NDServer::subscribeBack(const std::string& url)
{
  Name name(url);
  for (auto it = m_db.begin(); it != m_db.end();) {
    bool is_Prefix = it->prefix.isPrefixOf(name);
    if (is_Prefix) {
      //std::cout << "NDND (RV): Subscribe Back to " << url << std::endl;
      name.append("nd-info");
      name.appendTimestamp();
      Interest interest(name);
      interest.setInterestLifetime(3_s);
      interest.setMustBeFresh(true);
      interest.setNonce(4);
      interest.setCanBePrefix(false);
      // wait until entry confirmed
      if (!it->confirmed) {
        std::cout << "NDND (RV): Entry not confirmed, try again 1 sec later: " << interest << std::endl;
        m_scheduler->schedule(time::seconds(1), [this, url] {
          subscribeBack(url);
        });
        return;
      }
      m_face.expressInterest(interest,
                            std::bind(&NDServer::onSubData, this, _2),
                            std::bind(&NDServer::onNack, this, _1, _2),
                            std::bind(&NDServer::onSubTimeout, this, _1));
      m_scheduler->schedule(time::seconds(5), [this, url] {
          subscribeBack(url);
      });
    }
    ++it;
  }
}



void
NDServer::onSubTimeout(const Interest& interest)
{
  removeRoute(findEntry(interest.getName()));
}

void
NDServer::onSubData(const Data& data)
{

  DBEntry& entry = findEntry(data.getName());
  std::cout << "NDND (RV): Record Updated/Confirmed from " << entry.prefix;// << std::endl;
  //auto ptr = data.getContent().value();
  auto agv_state = reinterpret_cast<const AGV_STATE*>(data.getContent().value());
  auto ptr = agv_state->ip;
  memcpy(entry.ip, ptr, sizeof(entry.ip));
  entry.battery = agv_state->battery;
  entry.location = agv_state->location;
  std::cout << "   Battery: " << int(entry.battery) << " Location: " << int(entry.location) << std::endl;

}

int
NDServer::parseInterest(const Interest& interest, DBEntry& entry)
{

  // identify a Arrival Interest
  Name name = interest.getName();

  for (int i = 0; i < name.size(); i++)
  {
    Name::Component component = name.get(i);
    int ret = component.compare(Name::Component("arrival"));
    if (ret == 0)
    {
      Name::Component comp;
      // getIP
      comp = name.get(i + 1);
      memcpy(entry.ip, comp.value(), sizeof(entry.ip));
      // getPort
      comp = name.get(i + 2);
      memcpy(&entry.port, comp.value(), sizeof(entry.port));
      // getName
      comp = name.get(i + 3);
      int begin = i + 3;
      Name prefix;
      uint64_t name_size = comp.toNumber();
      for (int j = 0; j < name_size; j++) {
        prefix.append(name.get(begin + j + 1));
      }
      entry.prefix = prefix;
      std::cout << prefix << std::endl;
      std::cout << "NDND (RV): Arrival Name is " << entry.prefix.toUri() << std::endl;
      entry.confirmed = false;
      std::cout<< getFaceUri(entry) << "---------------------------------------"<<std::endl;

      auto it = std::find(std::begin(m_db), std::end(m_db), entry);
          // AddRoute and Subscribe Back
          if (m_db.end() == it){
          std::cout<<("new one !!!")<<std::endl;
          m_db.push_back(entry); 
          addRoute(getFaceUri(entry), entry);
          subscribeBack(entry.prefix.toUri());
          return 1;
          }
    }

  }
  // then it would be a Subscribe Interest
  return 0;
}

void
NDServer::run()
{
  m_ttl = 30 * 1000;
  //m_scheduler = new Scheduler(m_face.getIoService());
  m_face.processEvents();
}

void
NDServer::TaskRun()
{

	//start the socket to listen to the task
	int server_fd;
	struct sockaddr_in address;
	int opt = 1;
	int addrlen = sizeof(address);

     // Creating socket file descriptor
	if ((task_socket = socket(AF_INET, SOCK_DGRAM, 0)) == 0)
	{
		perror("socket failed");
	    exit(EXIT_FAILURE);
	}

	address.sin_family = AF_INET;
	address.sin_addr.s_addr = INADDR_ANY;
	address.sin_port = htons( 65431 );

	// Forcefully attaching socket to the port 8080
	if (bind(task_socket, (struct sockaddr *)&address, sizeof(address))<0)
	{
		perror("bind failed");
	    exit(EXIT_FAILURE);
	}
	task_address.sin_family = AF_INET;
	task_address.sin_addr.s_addr = INADDR_ANY;
	task_address.sin_port = htons( 65432 );
	std::cout<< "start reading task from handler"<< std::endl;
	NDServer::ReadTaskLoop();


}

void
NDServer::ReadTaskLoop()
{

	char buffer[1024] = {0};
	fd_set readfds;
	struct timeval tv;
	int result;
	FD_ZERO(&readfds);
	tv.tv_sec = 5;
	tv.tv_usec = 0;
	FD_SET(task_socket, &readfds);
	int valread = select(task_socket + 1, &readfds, NULL, NULL, &tv);

	if(valread>0)
	{
		valread = recv(task_socket, buffer, 1024, MSG_WAITALL);
		NDServer::TaskHandler(buffer);
	}
	else
	{
		std::cout<<"no Task" << std::endl;
		m_scheduler->schedule(time::seconds(1), [this] {NDServer::ReadTaskLoop();});
	}

}



void
NDServer::TaskHandler(char* buffer)
{

	//printf("%s\n",buffer );
        std::cout<< "buffer: " << buffer << std::endl;
	
    
    	std::stringstream test(buffer);
    	std::string segment;
    	std::vector<std::string> seglist;
    	while(std::getline(test, segment, '/'))
    	{
    		seglist.push_back(segment);
    	}
    	std::cout<< "seglist[0]: " << seglist[0] << std::endl;
    	std::cout<< "seglist[1]: " << seglist[1] << std::endl;
    	Task* t = new Task(stoi(seglist[0]), stoi(seglist[1]));
    	//Name name("task");
    	/*DBEntry agv_entry;
    	int d = 100;
    	bool no_agv = true;
    	for (auto it = m_db.begin(); it != m_db.end();) {
    		std::cout<< "[debug] " <<it->prefix << " Battery:" << int(it->battery) << " Loaction: " << int(it->location) << std::endl;
    		int distance = abs(t->destination - it->location);
     		//if((it->battery > 10) && (((it->battery - distance/3)) > 0)){  **** don't consider the battery part at the first evaluation
    			if( distance < d){
    				no_agv = false;
    				agv_entry = *it;
    				d = abs(t->destination - it->location);
    			}
    		//}
    		it++;
    	}*/
    	/*if(no_agv)
    	{
    		std::cout<< "no AGV, AGVS are at the low battery mode"<< std::endl;
    		char *ans = "0";  //answer with no available AGV.
    		sendto(task_socket, (const char *)ans, strlen(ans),  MSG_CONFIRM, (const struct sockaddr *) &task_address, (socklen_t)sizeof(task_address));
    	    m_scheduler->schedule(time::seconds(1), [this] {
    	        NDServer::ReadTaskLoop();
    	    });
    	}*/
    	
    	//For AGV 01
        	Name name1("/Task/AGV01");
        	//name.append("task");
        	name1.append(seglist[0]);
        	name1.append(seglist[1]);
            name1.appendTimestamp();
        	//std::cout<< "Broadcast the interest: " << name<<std::endl;
        	//std::cout<< "[debug] original task address:" << t << std::endl;
        	Interest interest1(name1);
        	interest1.setInterestLifetime(10_s);
        	interest1.setMustBeFresh(true);
        	interest1.setNonce(4);
        	interest1.setCanBePrefix(true);
        	/*t->state = ON_PROGRESS;
        	TASK_LOCATION task_location;
		 	task_location.location = t->destination;
		 	Buffer contentBuf;
		 	for(int i = 0; i < sizeof(struct TASK_LOCATION); i++)
		 	{
			 	contentBuf.push_back(*((uint8_t*)&task_location + i));
		 	}*/
		 	//interest.setApplicationParameters(reinterpret_cast<const uint8_t*>(contentBuf.data()), contentBuf.size());

    		m_face.expressInterest(interest1,
    				std::bind(&NDServer::onTaskData, this,  _2 , t), 
    				std::bind(&NDServer::onTaskNack, this , _1, _2, t),
    				std::bind(&NDServer::onTaskTimeout, this, _1, t));
    		m_scheduler->schedule(time::seconds(10), [this, t] {DeleteTask(t);});
    		
    		
    		//For agv 02
    		Name name2("/Task/AGV02");
        	//name.append("task");
        	name2.append(seglist[0]);
        	name2.append(seglist[1]);
            name2.appendTimestamp();
        	//std::cout<< "Broadcast the interest: " << name<<std::endl;
        	//std::cout<< "[debug] original task address:" << t << std::endl;
        	Interest interest2(name2);
        	interest2.setInterestLifetime(10_s);
        	interest2.setMustBeFresh(true);
        	interest2.setNonce(4);
        	interest2.setCanBePrefix(true);
        	t->state = ON_PROGRESS;
        	/*TASK_LOCATION task_location;
		 	task_location.location = t->destination;
		 	Buffer contentBuf;
		 	for(int i = 0; i < sizeof(struct TASK_LOCATION); i++)
		 	{
			 	contentBuf.push_back(*((uint8_t*)&task_location + i));
		 	}*/
		 	//interest.setApplicationParameters(reinterpret_cast<const uint8_t*>(contentBuf.data()), contentBuf.size());

    		m_face.expressInterest(interest2,
    				std::bind(&NDServer::onTaskData, this,  _2 , t), 
    				std::bind(&NDServer::onTaskNack, this , _1, _2, t),
    				std::bind(&NDServer::onTaskTimeout, this, _1, t));
    		m_scheduler->schedule(time::seconds(10), [this, t] {DeleteTask(t);});
    	}

void
NDServer::onTaskData(const Data& data, Task* t)
{       std::cout << "-----Task is taken----- " << data << std::endl;
        std::cout << ">> Content: " << std::string(reinterpret_cast<const char*>(data.getContent().value()), data.getContent().value_size()) << std::endl;
        std::cout << "Atleast logic and new script working" << std::endl;
        
        
        // Create a named pipe
    mkfifo("/tmp/myfifo", 0666);

    // Open the named pipe for writing
    int fd = open("/tmp/myfifo", O_WRONLY);

    // Write the message to the named pipe
    write(fd, "Task succeeded", 15);

    // Close the named pipe
    close(fd);
	/*/*std::cout << "-----Task is taken-----"<<std::endl;
	Name data_interest_name = data.getName();*/
		
	/*auto agv_state = reinterpret_cast<const AGV_STATE*>(data.getContent().value());
	std::cout<< "name:" << data_interest_name
		     <<  "agv name: " << agv_state->name
		     <<  "battery:"<< int(agv_state->battery)
		     <<"  location:"<< int(agv_state->location)
		     << std::endl;*/

	/*if (t->state == ON_PROGRESS)
	{
		//Mark the task state as Taken (succeed), and send the reposible AGV name back to taskhandler
		t->state = SUCCEED;
			 

		//Check if the AGV name is the same as the interest name

		/*std::string name1 = "/" + data_interest_name.get(0).toUri();
		std::string name2 = std::string(agv_state->name);
		std::cout << "[debug] name 1:" << name1<< std::endl;
		std::cout << "[debug] name 2:" << name2<< std::endl;
		if(name1 == name2)
		{*/	
			/*std::string ans = "1" + std::string(agv_state->name); //answer with task succeed, no resend
			sendto(task_socket, (const char *)ans.c_str(), strlen(ans.c_str()),  MSG_CONFIRM, (const struct sockaddr *) &task_address, (socklen_t)sizeof(task_address));
			m_scheduler->schedule(time::seconds(1), [this] {NDServer::ReadTaskLoop();});
		/*}
		// the task interest was forwarded to other clients.	
		else{
			std::string ans = "2" + std::string(agv_state->name); //answer with task succeed, resend
			sendto(task_socket, (const char *)ans.c_str(), strlen(ans.c_str()),  MSG_CONFIRM, (const struct sockaddr *) &task_address, (socklen_t)sizeof(task_address));
			m_scheduler->schedule(time::seconds(1), [this] {NDServer::ReadTaskLoop();});
		}
			 
	}
	else if (t->state == SUCCEED)
	{
		std::cout<< "Task is already taken" << std::endl;
	}
	std::cout << "---------------------------"<<std::endl;*/*/


}

void
NDServer::onTaskTimeout(const Interest& interest, Task* t )
{
	std::cout<<"Task Interest Time out"<< std::endl;
    //removeRoute(findEntry(interest.getName()));
	std::cout<< "Task " << t->GetTaskid() << " failed\n";
	char *ans = "5";
	sendto(task_socket, (const char *)ans, strlen(ans),  MSG_CONFIRM, (const struct sockaddr *) &task_address, (socklen_t)sizeof(task_address));
	m_scheduler->schedule(time::seconds(1), [this] {NDServer::ReadTaskLoop();});
}

void
NDServer::onTaskNack(const Interest& interest, const lp::Nack& nack, Task* t)
{
	//int id = t.GetTaskid();
	if (nack.getReason() == lp::NackReason(100) ){
		std::cout<< "this request as interest:" << interest << " has been asked to this client already. "<< std::endl;
		char *ans = "4";
		sendto(task_socket, (const char *)ans, strlen(ans),  MSG_CONFIRM, (const struct sockaddr *) &task_address, (socklen_t)sizeof(task_address));
	}
	else{
		std::cout << "NDND (RV): received Nack with reason " << nack.getReason()
		        << " for interest " << interest << std::endl;
		char *ans = "3";
		sendto(task_socket, (const char *)ans, strlen(ans),  MSG_CONFIRM, (const struct sockaddr *) &task_address, (socklen_t)sizeof(task_address));

	    //removeRoute(findEntry(interest.getName()));
	}
	m_scheduler->schedule(time::seconds(1), [this] {NDServer::ReadTaskLoop();});
}

void
NDServer::registerPrefix(const Name& prefix)
{
	  m_prefix = prefix;
	  m_scheduler = new Scheduler(m_face.getIoService());
	  auto prefixId = m_face.setInterestFilter(InterestFilter(m_prefix),
                                           bind(&NDServer::onInterest, this, _2), nullptr);
	  m_scheduler->schedule(time::seconds(1), [this] {
 	      NDServer::TaskRun();
 	  });

}

void 
NDServer::onNack(const Interest& interest, const lp::Nack& nack)
{
  std::cout << "NDND (RV): received Nack with reason " << nack.getReason()
            << " for interest " << interest << std::endl;
  removeRoute(findEntry(interest.getName()));
}

void
NDServer::onInterest(const Interest& request)
{
	DBEntry entry;
  int ret = parseInterest(request, entry);
  if (ret) {
    // arrival interest
    return;
  }
  Buffer contentBuf;
  bool isUpdate = false;
  int counter = 0;
  for (auto it = m_db.begin(); it != m_db.end();) {
    const auto& item = *it;
    using namespace std::chrono;
    milliseconds ms = duration_cast<milliseconds>(system_clock::now().time_since_epoch());
    //std::cout<< "tp " << item.tp << std::endl;
    //std::cout<< "ttl " << item.ttl << std::endl;
    // todo update tp ttl
    //if (item.tp + item.ttl < ms.count()) {
      // if the entry is out-of-date, erase it
    //  std::cout << "NDND (RV): Entry out date: " << it->prefix << std::endl;
    //  it = m_db.erase(it);
    //}
    //else {
      // else, add the entry to the reply if it matches
      struct RESULT result;
      result.V4 = item.v4? 1 : 0;
      memcpy(result.IpAddr, item.ip, 16);
      result.Port = item.port;

      result.Battery = item.battery;
      result.Location = item.location;

      for (int i = 0; i < sizeof(struct RESULT); i++) {
        contentBuf.push_back(*((uint8_t*)&result + i));
      }
      auto block = item.prefix.wireEncode();
      for (int i =0; i < block.size(); i++) {
        contentBuf.push_back(*(block.wire() + i));
      }
      //std::cout << "NDND (RV): Pushing Back one record " << std::endl;
      counter++;
      ++it;
      if (counter > 10)
        break;
   //}
  }

  auto data = make_shared<Data>(request.getName());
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
  //std::cout << "NDND (RV): Putting Data back: " << std::endl << *data << std::endl;
}

void
NDServer::removeRoute(DBEntry& entry)
{
  auto Interest = prepareRibUnregisterInterest(entry.prefix, entry.faceId, m_keyChain);
  m_face.expressInterest(Interest,
                         std::bind(&NDServer::onData, this, _2, entry),
                         nullptr, nullptr);
}

void
NDServer::addRoute(const std::string& url, DBEntry& entry)
{
	std::cout<<"add Route "<<url<<std::endl;
	std::cout<<"url:"<<url<<std::endl;
	auto Interest = prepareFaceCreationInterest(url, m_keyChain);
	m_face.expressInterest(Interest,
                         std::bind(&NDServer::onData, this, _2, entry),
                         nullptr, nullptr);
}

void
NDServer::onData(const Data& data, DBEntry& entry)
{
	Name ribRegisterPrefix("/localhost/nfd/rib/register");
	Name ribUnregisterPrefix("/localhost/nfd/rib/unregister");
	Name faceCreationPrefix("/localhost/nfd/faces/create");
	Name faceDestroyPrefix("/localhost/nfd/faces/destroy");
	if (ribRegisterPrefix.isPrefixOf(data.getName())) {
		Block response_block = data.getContent().blockFromValue();
		response_block.parse();
		int responseCode = readNonNegativeIntegerAs<int>(response_block.get(STATUS_CODE));
		std::string responseTxt = readString(response_block.get(STATUS_TEXT));
		// Get FaceId for future removal of the face
		if (responseCode == OK) {
			Block controlParam = response_block.get(CONTROL_PARAMETERS);
			controlParam.parse();
			Name route_name(controlParam.get(ndn::tlv::Name));
			int face_id = readNonNegativeIntegerAs<int>(controlParam.get(FACE_ID));
			int origin = readNonNegativeIntegerAs<int>(controlParam.get(ORIGIN));
			int route_cost = readNonNegativeIntegerAs<int>(controlParam.get(COST));
			int flags = readNonNegativeIntegerAs<int>(controlParam.get(FLAGS));

			std::cout << "\nRegistration of route succeeded:" << std::endl;
			std::cout << "Status text: " << responseTxt << std::endl;
			std::cout << "Route name: " << route_name.toUri() << std::endl;
			std::cout << "Face id: " << face_id << std::endl;
			std::cout << "Origin: " << origin << std::endl;
			std::cout << "Route cost: " << route_cost << std::endl;
			std::cout << "Flags: " << flags << std::endl;
			DBEntry& entry = findEntry(route_name);
			entry.confirmed = true;
			entry.faceId = face_id;

		}
		else {
			std::cout << "\nRegistration of route failed." << std::endl;
			std::cout << "Status text: " << responseTxt << std::endl;
		}
  }
  else if (ribUnregisterPrefix.isPrefixOf(data.getName())) {
	  Block response_block = data.getContent().blockFromValue();
	  response_block.parse();
	  int responseCode = readNonNegativeIntegerAs<int>(response_block.get(STATUS_CODE));
	  std::string responseTxt = readString(response_block.get(STATUS_TEXT));
	  if (responseCode == OK) {
		  std::cout << "Route removal success" << std::endl;
		  // remove the face
		  auto Interest = prepareFaceDestroyInterest(entry.faceId, m_keyChain);
		  m_face.expressInterest(Interest,
                             std::bind(&NDServer::onData, this, _2, entry),
                             nullptr, nullptr); 
	  }
	  else {
		  std::cout << "Removal of route failed." << std::endl;
		  std::cout << "Status text: " << responseTxt << std::endl;
	  }
  }
  else if (faceCreationPrefix.isPrefixOf(data.getName())) {
    Block response_block = data.getContent().blockFromValue();
    response_block.parse();
    int responseCode = readNonNegativeIntegerAs<int>(response_block.get(STATUS_CODE));
    std::string responseTxt = readString(response_block.get(STATUS_TEXT));

    // Get FaceId for future removal of the face
    if (responseCode == OK || responseCode == FACE_EXISTS) {
      Block status_parameter_block = response_block.get(CONTROL_PARAMETERS);
      status_parameter_block.parse();
      int face_id = readNonNegativeIntegerAs<int>(status_parameter_block.get(FACE_ID));
      entry.faceId = face_id;
      std::cout << responseCode << " " << responseTxt
                << ": Added Face (FaceId: " << entry.faceId
                << std::endl;

      auto Interest = prepareRibRegisterInterest(entry.prefix, entry.faceId, m_keyChain);
      m_face.expressInterest(Interest,
                             std::bind(&NDServer::onData, this, _2, entry),
                             nullptr, nullptr);
    }
    else {
      std::cout << "\nCreation of face failed." << std::endl;
      std::cout << "Status text: " << responseTxt << std::endl;
    }
  }
  else if (faceDestroyPrefix.isPrefixOf(data.getName())) {
    std::cout << "Face destroyed" << std::endl;
    for (auto it = m_db.begin(); it != m_db.end();) {
      bool is_Prefix = it->prefix.isPrefixOf(entry.prefix);
      if (is_Prefix) {
        std::cout << "NDND (RV): Erasing... " << it->prefix.toUri() << std::endl;
        it = m_db.erase(it);
        break;
      }
      ++it;
    }

  }
}

} // namespace ndnd
} // namespace ndnfree
