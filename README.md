# Wireless Coordinate-Following Mobile Robot

A mobile robot designed to receive two-dimensional target coordinates over a wireless link and convert them into motor commands. The project combines embedded C++, circuit design, PCB development, wireless communication, odometry and ultrasonic obstacle detection.

**Academic engineering project · Polytechnic School, University of São Paulo (POLI-USP)**

![Assembled coordinate-following robot](Carrinho.jpeg)

*The assembled robot and custom electronic interface board.*

## Hardware architecture

| Component | Function |
| --- | --- |
| NXP FRDM-KL25Z | ARM Cortex-M0+ microcontroller development board |
| nRF24L01+ radio modules | Wireless transmission of target coordinates and robot status |
| L298N dual H-bridge | Motor direction and drive control |
| Two DC motors | Differential-drive locomotion |
| LM393-based wheel encoder | Pulse-based travel-distance estimation |
| HC-SR04 ultrasonic sensor | Obstacle detection |
| Custom interface PCB | Electrical integration of the control and peripheral modules |

## Embedded control

The firmware was developed in C++ using Mbed. It receives a fixed-length, eight-character radio message containing two signed coordinate values. For example:

| Message | Decoded target |
| --- | --- |
| +123-456 | X = +123, Y = −456 |

The robot acknowledges the received command, selects the movement direction based on the target coordinates, and executes sequential movements along the coordinate axes.

Wheel-encoder pulses are counted through an interrupt routine to estimate displacement. PWM outputs regulate the motor commands, while direction signals operate the H-bridge. Ultrasonic distance measurements are used to detect an obstacle and trigger programmed avoidance maneuvers.

This is a relative-motion approach based on encoder measurements and timed turns, rather than absolute localization, GPS or SLAM.

## Electronic design

I designed the robot's interface PCB in KiCad to integrate the microcontroller, motor control signals and peripheral connections. The original editable electronic designs are included:

- [KiCad schematic](PCB_carrinho.kicad_sch)
- [KiCad PCB layout](PCB_carrinho.kicad_pcb)
- [KiCad project](PCB_carrinho.kicad_pro)

## Firmware

- [Robot control source code](provisorio_HRC.cpp)

The archived source includes radio reception and acknowledgements, coordinate parsing, PWM and direction control, interrupt-based encoder counting, ultrasonic timing, and obstacle-response routines.

The original build requires a compatible Mbed environment for the FRDM-KL25Z and the nRF24L01P library. The repository contains the robot-side code and design files, but not a complete standalone build environment or transmitter firmware.

## Results and limitations

The robot was physically assembled and tested. The project demonstrates integration of wireless commands, embedded control, motor actuation and sensor feedback on a real prototype.

The navigation algorithm uses calibrated timed rotations and wheel-distance estimates, so accuracy depends on the mechanical setup, wheel slip, encoder calibration and test conditions. No quantitative positioning-accuracy dataset or comprehensive validation suite is included in this archive.

## My contribution

I designed the interface PCB, developed the robot firmware, assembled the hardware and tested its navigation. This repository documents the coordinate-following robot that I developed as part of the laboratory course.

## Author

**Lucas Soares de Lyra** — Electrical Engineering, POLI-USP.
