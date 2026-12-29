# Eco-Smart Automated Greenhouse

An embedded greenhouse monitoring, irrigation and access control system built on the STM32F103C8T6 (Blue Pill), developed as a group project for the Microprocessor Interfacing & Embedded System Lab (CSE331L) course.

![Hardware prototype](images/prototype.jpg)

## Group Members

- Arpa Deb
- A.K.M. Fazley Rabbi
- Anika Mehreen

## Features

- Monitors temperature, humidity and soil moisture
- Switches a water pump on when the soil is dry and off when it is wet
- Indicates low, normal and high temperature with LEDs
- Detects a person at the entrance and requests a 4-digit PIN, with three attempts and a 10-second limit
- Opens a servo-driven gate after a correct PIN, or automatically when a person approaches the exit
- Displays live readings and security prompts on an OLED screen

## System Overview

![Block diagram](images/block-diagram.png)

## Hardware and Pin Configuration

| Component | Pins |
|---|---|
| Servo motor (gate) | PA0 (TIM2 PWM) |
| Soil moisture sensor | PA1 (ADC1) |
| DHT11 temperature and humidity sensor | PA2 |
| Relay module (water pump, active low) | PA3 |
| Access denied LED | PA4 |
| Security mode LED | PA6 |
| HC-SR04 ultrasonic sensor, entry | PA9 (trigger), PA8 (echo) |
| HC-SR04 ultrasonic sensor, exit | PA12 (trigger), PA11 (echo) |
| Low, high and normal temperature LEDs | PB0, PB1, PB10 |
| 0.96-inch SSD1306 OLED display | I2C1 |
| 4x4 matrix keypad | PB3, PB4, PB5, PB8 (inputs), PB12 to PB15 (outputs) |

## Software

The firmware is written in C with the STM32 HAL library, using STM32CubeMX and Keil uVision. The application code is in [`Core/Src/main.c`](Core/Src/main.c).


## Concepts Applied

GPIO, ADC, timers, PWM, I2C communication, sensor interfacing, keypad scanning and timed control logic.

