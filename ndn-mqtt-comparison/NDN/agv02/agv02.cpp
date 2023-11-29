# SPDX-FileCopyrightText: 2023 fortiss GmbH
# SPDX-License-Identifier: GPLv3.0
# SPDX-FileContributor: Parth Anand, fortiss

#include <ndn-cxx/face.hpp>
#include <ndn-cxx/security/key-chain.hpp>
#include <ndn-cxx/security/validator-config.hpp>
#include <ndn-cxx/security/signing-helpers.hpp>

#include <iostream>
#include <unistd.h>
#include <thread>
#include <string>
#include <cstdlib>
#include <random>
#include <ctime>


std::string AGV1content = "";
std::string AGV1position = "";
std::string AGV1battery = "";
int agv2pos=0;
int agv2battery=90;
int intAGV2battery = 40;
int intAGV1position;
int intAGV1battery;
int ccount=0;
int agv1count = 0;
bool AGV2Busy = false;
std::string AGV1busystr = "";


namespace ndn {

namespace examples {

class Producer
{
public:
  void
  run()
  {
      
    m_face.setInterestFilter("/AGV/02/state",
                             std::bind(&Producer::onInterest, this, _1, _2),
                             nullptr, // RegisterPrefixSuccessCallback is optional
                             std::bind(&Producer::onRegisterFailed, this, _1, _2));
                             
    m_face.setInterestFilter("/Task/AGV02",
                             std::bind(&Producer::onTask, this, _1, _2),
                             nullptr, // RegisterPrefixSuccessCallback is optional
                             std::bind(&Producer::onRegisterFailed, this, _1, _2));                         
                             
    auto cert = m_keyChain.getPib().getDefaultIdentity().getDefaultKey().getDefaultCertificate();
    m_certServeHandle = m_face.setInterestFilter(security::extractIdentityFromCertName(cert.getName()),
                             [this, cert] (auto&&...) {
                               m_face.put(cert);
                             },
                             std::bind(&Producer::onRegisterFailed, this, _1, _2));                         
    //m_face.processEvents(ndn::time::milliseconds(6000));
    m_face.processEvents();
  }

private:
  
  void
  onInterest(const InterestFilter&, const Interest& interest)
  {
    
    std::cout << ">> I: " << interest << std::endl; 
    agv1count=agv1count+2;
    std::cout << "<< agv1count: " << agv1count << std::endl;
    std::srand(std::time(0));
    agv2pos=rand()%90+10;
    agv2battery=rand()%90+10;
    std::cout << "<< agv2battery: " << agv2battery << std::endl;
    std::cout << "AGV2position:  " <<agv2pos<< std::endl;
    std::string content("AGV02 : Pos: "+std::to_string(agv2pos)+", Battery "+std::to_string(agv2battery)+"%");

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
    ccount=ccount+1;
    
    
    
    std::string uri = interest.toUri();
    std::string temp = uri.substr(uri.find("/", 12) + 1);
    
    std::cout << "<< ccount: " << ccount << std::endl;
  
    
    
    
    int task_dest = std::stoi(temp.substr(0, temp.find("/")));
    std::cout << "task dest :  " <<task_dest<< std::endl;
    std::cout << "AGV1busystr :  " <<AGV1busystr<< std::endl;
    std::cout << "AGV2position:  " <<agv2pos<< std::endl;
    std::cout << "AGV1position:  " <<intAGV1position<< std::endl;
    if (AGV1busystr=="1"){
   std::cout << "AGV1 is down, so AGV2 will do the task  " << std::endl;
   std::string content("AGV02 will do task: Pos:"+std::to_string(agv2pos)+", Battery "+std::to_string(agv2battery)+"%");
    // Create Data packet
    auto data = make_shared<Data>(interest.getName());
    data->setFreshnessPeriod(4_s);
    data->setContent(reinterpret_cast<const uint8_t*>(content.data()), content.size());

    
    m_keyChain.sign(*data);
    
    std::cout << "<< D: " << *data << std::endl;
    m_face.put(*data);}
    
    
    else if(agv2battery<25 or intAGV1battery<25){
        if(agv2battery>intAGV1battery){
            std::cout << ">> AGV2battery: " << agv2battery << " AGV1battery: "<<intAGV1battery<<"  : agv02 will do the task as ts battery is more than agv01"<< std::endl;
            
            
            std::string content("AGV02 will do task: Pos:"+std::to_string(agv2pos)+", Battery "+std::to_string(agv2battery)+"%");
    // Create Data packet
    auto data = make_shared<Data>(interest.getName());
    data->setFreshnessPeriod(4_s);
    data->setContent(reinterpret_cast<const uint8_t*>(content.data()), content.size());

    
    m_keyChain.sign(*data);
    
    std::cout << "<< D: " << *data << std::endl;
    m_face.put(*data);}
      else{
        std::cout << ">> AGV2battery: " << agv2battery << " AGV1battery: "<<intAGV1battery<<"  : agv01 will do the task as its battery is more than agv02"<< std::endl;}}
    
    else if((abs(agv2pos-task_dest))<(abs(intAGV1position-task_dest))){
    
    
    
    std::string content("AGV02 will do task: Pos:"+std::to_string(agv2pos)+", Battery "+std::to_string(agv2battery)+"%");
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
    Name interestName("/AGV/01/state");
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
    AGV1content = std::string(reinterpret_cast<const char*>(data.getContent().value()), data.getContent().value_size());
    AGV1position = AGV1content.substr(13, 2);
    std::cout << "Taking agv1 position :  " << AGV1position << std::endl;
    
    AGV1battery = AGV1content.substr(25, 2);
    AGV1busystr = AGV1content.substr(36, 1);
    std::cout << ">> AGV1 busy state:  " << AGV1busystr << std::endl;
    std::cout << ">> AGV1 battery:  " << AGV1battery << std::endl;
    intAGV1position = std::stoi(AGV1position);
    intAGV1battery = std::stoi(AGV1battery);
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

} // namespace examples
} // namespace ndn






int main()
{
  //std::srand(std::time(nullptr));  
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

 
