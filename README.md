# NXP Application Code Hub
[<img src="https://mcuxpresso.nxp.com/static/icon/nxp-logo-color.svg" width="100"/>](https://www.nxp.com)

## FRDM‑RW612 Wi‑Fi Access Point to Ethernet Layer‑2 Bridging Demonstration
This example demonstrates Layer‑2 bridging between the Wi‑Fi Access Point interface (uAP0) and the Ethernet interface (eth0) on the FRDM‑RW612 development board. It showcases how packets received on Wi‑Fi can be forwarded to Ethernet and vice‑versa using lwIP, NXP’s Wi‑Fi middleware, and the RW612 tri‑radio architecture.

#### Boards: FRDM-RW612
#### Categories: Wireless Connectivity, RTOS, Bridge
#### Peripherals: Wi-Fi, ETHERNET
#### Toolchains: MCUXpresso IDE

## Table of Contents
1. [Software](#step1)
2. [Hardware](#step2)
3. [Setup](#step3)
4. [Results](#step4)
5. [FAQs](#step5) 
6. [Support](#step6)
7. [Release Notes](#step7)

## 1. Software<a name="step1"></a>
- [MCUXpresso 24.12.148 or newer.](https://nxp.com/mcuxpresso)
- [MCUXpresso for VScode 1.5.61 or newer](https://www.nxp.com/products/processors-and-microcontrollers/arm-microcontrollers/general-purpose-mcus/lpc800-arm-cortex-m0-plus-/mcuxpresso-for-visual-studio-code:MCUXPRESSO-VSC?cid=wechat_iot_303216)
- [SDK Version 25.09.000 for FRDM-RW612](https://mcuxpresso.nxp.com/en/select)

## 2. Hardware<a name="step2"></a>
- [FRDM-RW612](https://www.nxp.com/design/design-center/development-boards-and-designs/FRDM-RW612)

![](images/RW612_platform.png)

## 3. Setup<a name="step3"></a>

### 3.1 Step 1
1. Open MCUXpresso IDE, in the Quick Start Panel, choose Import from Application Code Hub

![](images/import_project_1.png)

2. Enter the demo name in the search bar.

![](images/import_project_2.png)

3. Click Copy GitHub link, MCUXpresso IDE will automatically retrieve project attributes, then click Next>.

![](images/import_project_3.png)

4. Select main branch and then click Next>, Select the MCUXpresso project, click Finish button to complete import.

![](images/import_project_4.png)


### 3.2 Prepare demo
1. Connect FRDM-RW612 board to your computer via the MCU-Link board.											  

2. Connect Ethernet cable to the Ethernet slot of FRDM-RW612 board.

3.  Open a serial terminal with the following settings:
    - 115200 baud rate
    - 8 data bits
    - No parity
    - One stop bit
    - No flow control

4.  Download the program to the target board.
5.  Either press the reset button on your board or launch the debugger in your IDE to begin running the demo.

## 4. Results<a name="step4"></a>
1. Boot Logs
Press the RESET button on the RW612 board to observe the booting logs.

Example logs
	
	=======================================
	W-Fi Ethernet Bridge Demo
	========================================
	Initialize CLI
	========================================
	CLI Build: Feb 18 2026 [16:44:44]
	Copyright  2024  NXP
	MCU Board: FRDM-RW612
	========================================

	MCU wakeup source 0x0...
	Initialize WLAN Driver
	========================================
	Initializing PHY...
	STA MAC Address: C0:95:DA:01:55:DD 

	ETH: flags=0x3f up=1 link=1 hwlen=6

	ETH: mac=54:27:8d:46:f1:68

	ETH: linkoutput=802FD85, input=802F8B9
	board_type: 2, board_type mapping: 
	0----QFN
	1----CSP
	2----BGA
	app_cb: WLAN initialized
	========================================
	WLAN CLIs are initialized
	========================================
	ENHANCED WLAN CLIs are initialized
	========================================
	HOST SLEEP CLIs are initialized
	========================================
	CLIs Available:
	========================================

	help 
	clear 
	wlan-version 
	wlan-mac 
	wlan-thread-info 
	wlan-net-stats 
	wlan-set-mac <MAC_Address>
	wlan-scan 
	wlan-scan-opt ssid <ssid> bssid ...
	wlan-add <profile_name> ssid <ssid> bssid...
	wlan-remove <profile_name>
	... 
	========================================

2. Start uAP (uap0) as Access Point
Run the following commands on the board:

wlan-add xyz ssid NXPTEST role uap channel 6 wpa2 psk 12345678
wlan-start-network xyz

Command Description:
- ssid NXPTEST  : SSID name of the AP
- role uap      : Configure interface as Micro AP
- channel 6     : Operating channel
- wpa2 psk      : Security configuration
- wlan-start-network xyz : Start the configured network

After execution:
- Mobile device can connect to SSID: NXPTEST
- uap0 interface will be active

3. IP assign to Br0 
Logs:
	 DHCP state       : REQUESTING
	 DHCP state       : BOUND

	 IPv4 Address     : 192.168.1.247
	 IPv4 Subnet mask : 255.255.255.0
	 IPv4 Gateway     : 192.168.1.1

4. Traffic Flow
- Flow 1:
	Mobile -> br0(DUT) -> External AP -> AP Backend PC (eth0)

- Flow 2:
	AP Backend PC (eth0) -> External AP -> br0(DUT) -> Mobile

Both flows can be verify using:
- ping
- iperf

5. iPerf Testing Procedure
Case A: Mobile as Server, eth0 as Client
On Mobile:
iperf -s

On eth0 device:
iperf -c 192.168.1.20 -t 20

Case B: eth0 as Server, Mobile as Client
On eth0 device:
iperf -s

On Mobile:
iperf -c 192.168.1.25 -t 20

6. Test Verification
- Ping successful in both directions
- iPerf throughput validated
- Bridge forwarding confirmed
- Bidirectional communication verified

## 5. FAQs<a name="step5"></a>
*Include FAQs here if appropriate. If there are none, then remove this section.*

## 6. Support<a name="step6"></a>
*Provide URLs for help here.*

#### Project Metadata

<!----- Boards ----->
[![Board badge](https://img.shields.io/badge/Board-FRDM&ndash;RW612-blue)]()

<!----- Categories ----->
[![Category badge](https://img.shields.io/badge/Category-WIRELESS%20CONNECTIVITY-yellowgreen)](https://mcuxpresso.nxp.com/appcodehub?category=wireless_connectivity)
[![Category badge](https://img.shields.io/badge/Category-RTOS-yellowgreen)](https://mcuxpresso.nxp.com/appcodehub?category=rtos)
[![Category badge](https://img.shields.io/badge/Category-BRIDGE-yellowgreen)](https://mcuxpresso.nxp.com/appcodehub?category=bridge)

<!----- Peripherals ----->
[![Peripheral badge](https://img.shields.io/badge/Peripheral-WI&ndash;FI-yellow)](https://mcuxpresso.nxp.com/appcodehub?peripheral=wifi)
[![Peripheral badge](https://img.shields.io/badge/Peripheral-ETHERNET-yellow)](https://mcuxpresso.nxp.com/appcodehub?peripheral=ethernet)

<!----- Toolchains ----->
[![Toolchain badge](https://img.shields.io/badge/Toolchain-MCUXPRESSO%20IDE-orange)](https://mcuxpresso.nxp.com/appcodehub?toolchain=mcux)

Questions regarding the content/correctness of this example can be entered as Issues within this GitHub repository.

>**Warning**: For more general technical questions regarding NXP Microcontrollers and the difference in expected functionality, enter your questions on the [NXP Community Forum](https://community.nxp.com/)

[![Follow us on Youtube](https://img.shields.io/badge/Youtube-Follow%20us%20on%20Youtube-red.svg)](https://www.youtube.com/NXP_Semiconductors)
[![Follow us on LinkedIn](https://img.shields.io/badge/LinkedIn-Follow%20us%20on%20LinkedIn-blue.svg)](https://www.linkedin.com/company/nxp-semiconductors)
[![Follow us on Facebook](https://img.shields.io/badge/Facebook-Follow%20us%20on%20Facebook-blue.svg)](https://www.facebook.com/nxpsemi/)
[![Follow us on Twitter](https://img.shields.io/badge/X-Follow%20us%20on%20X-black.svg)](https://x.com/NXP)

## 7. Release Notes<a name="step7"></a>
| Version | Description / Update                           | Date                        |
|:-------:|------------------------------------------------|----------------------------:|
| 1.0     | Initial release on Application Code Hub        | February 25<sup>th</sup> 2026 |
