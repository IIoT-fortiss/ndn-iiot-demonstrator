# SPDX-FileCopyrightText: 2023 fortiss GmbH
# SPDX-License-Identifier: GPLv3.0
# SPDX-FileContributor: Parth Anand, fortiss

#include <ndn-cxx/face.hpp>
#include <ndn-cxx/security/validator-config.hpp>
#include <ndn-cxx/security/key-chain.hpp>
#include <ndn-cxx/security/signing-helpers.hpp>

#include <iostream>
#include <unistd.h>
#include <thread>
#include <string>
#include <cstdlib>
#include <random>
#include <ctime>


std::string AGV2content = "";
std::string AGV2position = "";
std::string AGV2battery = "";
int agv1pos=0;
int agv1battery=90;
int intAGV1battery = 90;
int intAGV2position;
int intAGV2battery;
int task_dest;
int ccount=0;
int agv2count = 0;
bool AGV1Busy = false;
std::string AGV2busystr = "";

 
// Enclosing code in ndn simplifies coding (can also use `using namespace ndn`)
namespace ndn {
// Additional nested namespaces should be used to prevent/limit name conflicts
namespace examples {

class Consumer
{
public:
  Consumer()
  {
    m_validator.load("trust-schema.conf");
  }

  void
  run()
  {
    while(true){
    Name interestName("/AGV/02/state");
    interestName.appendVersion();

    Interest interest(interestName);
    interest.setMustBeFresh(true);
    interest.setInterestLifetime(6_s); // The default is 6 seconds
    

    
    
    std::cout << "Sending Interest " << interest << std::endl;
    m_face.expressInterest(interest,
                           std::bind(&Consumer::onData, this,  _1, _2),
                           std::bind(&Consumer::onNack, this, _1, _2),
                           std::bind(&Consumer::onTimeout, this, _1));

    // processEvents will block until the requested data is received or a timeout occurs
    m_face.processEvents();
    std::cout << "Going to sleep for 6s  " << std::endl;
    sleep(6);
    }
  }

private:
  void
  onData(const Interest&, const Data& data)
  {
    std::cout << "Received Data " << data << std::endl;
    std::cout << ">> Content: " << std::string(reinterpret_cast<const char*>(data.getContent().value()), data.getContent().value_size()) << std::endl;
    AGV2content = std::string(reinterpret_cast<const char*>(data.getContent().value()), data.getContent().value_size());
    AGV2position = AGV2content.substr(13, 2);
    AGV2battery = AGV2content.substr(25, 2);
    
    std::cout << ">> AGV2 position:  " << AGV2position << std::endl;
    std::cout << ">> AGV2 battery:  " << AGV2battery << std::endl;
    intAGV2position = std::stoi(AGV2position);
    intAGV2battery = std::stoi(AGV2battery);
    
    
    
    m_validator.validate(data,
                         [] (const Data&) {
                           std::cout << "Data conforms to trust schema" << std::endl;
                         },
                         [] (const Data&, const security::ValidationError& error) {
                           std::cout << "Error authenticating data: " << error << std::endl;
                         });
  }

  void
  onNack(const Interest&, const lp::Nack& nack) const
  {
    std::cout << "Received Nack with reason " << nack.getReason() << std::endl;
  }

  void
  onTimeout(const Interest& interest) const
  {
    std::cout << "Timeout for " << interest << std::endl;
  }

private:
  Face m_face;
  ValidatorConfig m_validator{m_face};
};

class Producer
{
public:
  void
  run()
  {
    
    m_face.setInterestFilter("/AGV/01/state",
                             std::bind(&Producer::onInterest, this, _1, _2),
                             nullptr, // RegisterPrefixSuccessCallback is optional
                             std::bind(&Producer::onRegisterFailed, this, _1, _2));
                             
    m_face.setInterestFilter("/Task/AGV01",
                             std::bind(&Producer::onTask, this, _1, _2),
                             nullptr, // RegisterPrefixSuccessCallback is optional
                             std::bind(&Producer::onRegisterFailed, this, _1, _2));
                         

    auto cert = m_keyChain.getPib().getDefaultIdentity().getDefaultKey().getDefaultCertificate();
    m_certServeHandle = m_face.setInterestFilter(security::extractIdentityFromCertName(cert.getName()),
                             [this, cert] (auto&&...) {
                               m_face.put(cert);
                             },
                             std::bind(&Producer::onRegisterFailed, this, _1, _2));
    
    m_face.processEvents();
  }

private:
  void
  onInterest(const InterestFilter&, const Interest& interest)
  {
    std::srand(std::time(nullptr));  
    int rand_val = std::rand();
    std::cout << "rand val generated: " << rand_val << std::endl;
    AGV1Busy = (rand_val % 2) == 1;
    
    std::cout << "AGV1BusyVal " << AGV1Busy << std::endl;
    
    std::cout << ">> I: " << interest << std::endl;
    agv2count=agv2count+2;
    std::cout << "<< agv2count: " << agv2count << std::endl;
    std::srand(std::time(0));
    agv1pos=rand()%90+10;
    agv1battery=rand()%90+10;
    std::cout << "<< agv1pos: " << agv1pos << std::endl;
    std::cout << "<< agv1battery: " << agv1battery << std::endl;
    std::string content("AGV01 : Pos: "+ std::to_string(agv1pos)+", Battery "+std::to_string(agv1battery)+"%, Busy: " + std::to_string(AGV1Busy));
    std::cout << "<< Content to transmit: " << content << std::endl;

    // Create Data packet
    auto data = make_shared<Data>(interest.getName());
    data->setFreshnessPeriod(10_s);
    data->setContent(reinterpret_cast<const uint8_t*>(content.data()), content.size());

    
    m_keyChain.sign(*data);
    
    std::cout << "<< D: " << *data << std::endl;
    m_face.put(*data);
  }
  void
  onTask(const InterestFilter&, const Interest& interest)
  {
    std::cout << ">> I: " << interest << std::endl;
    
    //std::string temp;
    
    ccount=ccount+1;
     std::string uri = interest.toUri();
     std::string temp = uri.substr(uri.find("/", 12) + 1);
     
   int task_dest = std::stoi(temp.substr(0, temp.find("/")));
    std::cout << "Task_dest: " << task_dest << std::endl;  
   std::cout << "AGV1 busy state: " << to_string(AGV1Busy) << std::endl;
   if (to_string(AGV1Busy)=="1"){
   std::cout << "AGV1 is down, so AGV2 will do the task  " << std::endl;}
   
   else if(agv1battery<25 or intAGV2battery<25){
        if(agv1battery>=intAGV2battery){
            std::cout << ">> AGV1battery: " << agv1battery << "AGV2battery: "<<intAGV2battery<<"  : agv01 will do the task as its battery is more than agv02"<< std::endl;
            
            
            std::string content("AGV01 will do task: Pos:"+std::to_string(agv1pos)+", Battery "+std::to_string(agv1battery)+"%");
    // Create Data packet
    auto data = make_shared<Data>(interest.getName());
    data->setFreshnessPeriod(4_s);
    data->setContent(reinterpret_cast<const uint8_t*>(content.data()), content.size());

    
    m_keyChain.sign(*data);
    
    std::cout << "<< D: " << *data << std::endl;
    m_face.put(*data);}
      else{
        std::cout << ">> AGV1battery: " << agv1battery << "AGV2battery: "<<intAGV2battery<<"  : agv02 will do the task as its battery is more than agv01"<< std::endl;}}
    
   else if((abs(agv1pos-task_dest))<=(abs(intAGV2position-task_dest))){
     
    
    std::string content("AGV01 will do task: Pos: "+std::to_string(agv1pos)+", Battery "+std::to_string(agv1battery)+"%");
    // Create Data packet
    auto data = make_shared<Data>(interest.getName());
    data->setFreshnessPeriod(4_s);
    data->setContent(reinterpret_cast<const uint8_t*>(content.data()), content.size());

    
    m_keyChain.sign(*data);
    

    
    std::cout << "<< D: " << *data << std::endl;
    m_face.put(*data);
    }
    
    
  }

  void
  onRegisterFailed(const Name& prefix, const std::string& reason)
  {
    std::cerr << "ERROR: Failed to register prefix '" << prefix
              << "' with the local forwarder (" << reason << ")" << std::endl;
    m_face.shutdown();
  }

private:
  Face m_face;
  KeyChain m_keyChain;
  ScopedRegisteredPrefixHandle m_certServeHandle;
};

} // namespace examples
} // namespace ndn

int main()
{ 
   
  ndn::examples::Producer producer;
  ndn::examples::Consumer consumer;

  // Create threads
  std::thread producerThread(&ndn::examples::Producer::run, &producer);
  std::thread consumerThread(&ndn::examples::Consumer::run, &consumer);

  // Wait for threads to finish
  producerThread.join();
  consumerThread.join();

  return 0;
} 
