// AUTHOR: Zhiyi Zhang
// EMAIL: zhiyi@cs.ucla.edu
// License: LGPL v3.0

#include <ndn-cxx/name.hpp>
#include <ndn-cxx/face.hpp>
#include <ndn-cxx/util/scheduler.hpp>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <ifaddrs.h>
#include <iostream>


namespace ndn {
namespace ndnd {

class DBEntry
{
public:
  bool v4;
  // An entry is not confirmed until route registeration succeed
  bool confirmed;
  uint8_t ip[16];
  uint16_t port;
  uint32_t ttl;
  uint64_t tp;
  Name prefix;
  int faceId;
  uint8_t battery = 0;
  uint8_t location = 0;
  bool operator == (const DBEntry & entry) const
  {
	std::string ip1 = "";
	std::string ip2 = "";
	ip1 += inet_ntoa(*(in_addr*)(ip));
	ip2 += inet_ntoa(*(in_addr*)(entry.ip));
	//std::cout<<"!!!!"<< ip1 << "!!!!" << ip2<< std::endl;
        //std::cout<<"!!!!"<< prefix.toUri()<< "!!!!" << entry.prefix.toUri();
	if ( (ip1 != ip2)){
	    return false;
	}
	if (prefix.toUri() != entry.prefix.toUri()){
	    return false;
	}
  	return true;
  }  // c1 == c2 
};

class Task {

   public:
	   
	  Task(int t_id, int dest);
	  int state;
      const int destination;
      int GetTaskid() {return Task_id;}

   private:
      int Task_id;
      bool taken = false;

 
};
 




class NDServer
{
public:
  void
  registerPrefix(const Name& prefix);

  void
  run();
  
  void
  TaskRun();
  
  //void 
  //TaskHandler();
private:
  // if subscribe interest, return 0; if arrival interest, return 1
  int
  parseInterest(const Interest& request, DBEntry& entry);

  void
  subscribeBack(const std::string& url);

  void
  onSubData(const Data& data);
  void
  onSubTimeout(const Interest& interest);

  void
  addRoute(const std::string& url, DBEntry& entry);

  DBEntry&
  findEntry(const Name& name);

  void
  removeRoute(DBEntry& entry);

  void
  onInterest(const Interest& request);
  void
  onData(const Data& data, DBEntry& entry);
  void 
  onNack(const Interest& interest, const lp::Nack& nack);
  void
  onTaskData(const Data& data, Task* t);
  void
  onTaskTimeout(const Interest& interest, Task* t );
  void
  onTaskNack(const Interest& interest, const lp::Nack& nack, Task* t);
  void
  TaskHandler(char* buffer);
  void 
  ReadTaskLoop();



private:
  Name m_prefix;
  uint64_t m_ttl;
  Face m_face;
  KeyChain m_keyChain;
  Scheduler *m_scheduler;
  std::list<DBEntry> m_db;
  int task_ID = 0;
  int task_socket;
  struct sockaddr_in task_address;

};

} // namespace ndnd
} // namespace ndn
