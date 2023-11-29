# NDN-IIoT-demonstrator


The current code relates with ongoing work at the [fortiss IIoT Lab](https://www.fortiss.org/en/research/fortiss-labs/detail/iiot-lab), Named Data Networking-Industrial IoT (NDN-IIoT) demonstrator.

On this demonstrator we are currently exploring advantages of NDN against other Publish/Subscribe approaches such as MQTT for mobile IoT environments. Particular focus relates with IIoT environments, where critical applications co-exist with other applications such as Audio/Video.

The Labs and demonstrator are open and based on open-source software. **Contact us for a visit**!

## 1. Getting started

There are currently two proposed settings that can be replicated:
- [NDNND-MQTT](https://git.fortiss.org/iiot/ndn-iiot-demonstrator/-/tree/main/ndnnd-mqtt-comparison?ref_type=heads). We have explored the used of a centralised version of the [NDN](https://en.wikipedia.org/wiki/Named_data_networking) architecture.

- [NDN-MQTT](https://git.fortiss.org/iiot/ndn-iiot-demonstrator/-/tree/main/ndnnd-mqtt-comparison?ref_type=heads). Here we use the original ndn-ccnx version, which provides support for decentralisation.


Our demonstrator integrates the following hardware and software:
- nodes emulating AGVs are based on Raspberry PI 4 (4GB RAM, 64-bit quad-core Cortex-A72 processor).
- a task server application based on Python runs on a Lenovo laptop.
- for MQTT, the MQTT broker runs on an Intel NUC 10.


## 2. Contributing
feel free to contribute to the current release. Please consider the guidelines in CONTRIBUTING.md.

## 3. License
- Code and documentation copyright 2023 fortiss GmbH, under the GPL license.
- Documentation is licensed under CC.

## 4. Credits and Acknowledgements

NDN-IIoT is a project currently supported by fortiss.

The NDN-IIoT Team since 2022 is:
- Parth Anand
- Rute C. Sofia

The NDN-ND team in 2022 was:
- Wen-Yu Chung
- Rute C. Sofia

