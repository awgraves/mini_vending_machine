# Mini Vending Machine
A tabletop-sized vending machine with a touchscreen and moving retrieval basket.

Watch the demo & build video on youtube! 👇

[![Mini Vending Machine Video](https://img.youtube.com/vi/BVjCkltULwU/maxresdefault.jpg)](https://www.youtube.com/watch?v=BVjCkltULwU)

## Features
- Touchscreen input
- 2-axis moving retrieval basket
- RGB led lights
- 6 cubbies holding up to 4 items each
- Magnetic cable connections in rear of cubbies

## Technical Highlights
- Distributed system w/ 3 independent nodes networked over CAN
- [Zephyr RTOS](https://docs.zephyrproject.org/latest/introduction/index.html) running on all MCUs
- [LVGL graphics](https://lvgl.io/)
- Includes a couple "hardware hacked" modules, specifically the MCP2515 boards and the RGB led strip
- Most major parts are custom 3D prints I designed specifically for this project

## Fault Handling
The firmware reports faults on screen with descriptive messages.  
Example screenshots can be found 👉 [here](./docs/screenshots).

## AI Usage
All part designs, circuits, and firmware are my own - ***not*** AI.

I did, however, use AI in the following ways:
1. as an aid in searching for available hardware / material options
2. as a supplemental learning resource for Zephyr RTOS
3. as an occasional code reviewer / aid in debugging

## Hardware / Parts
See the off-the-shelf parts list 👉 [here](./docs/parts_list.md)  
And the custom 3d printed parts 👉 [here](./docs/3d/custom_parts.md)

## Schematics
![Mini Vending Machine](./docs/wiring/1_mini_vending_machine.png)

![Controller Node](./docs/wiring/2_controller_node.png)

![Gantry Node](./docs/wiring/3_gantry_node.png)

![Stepper Module](./docs/wiring/4_stepper_module.png)

![Modified Can Module](./docs/wiring/5_modified_can_module.png)

![Dispenser Node](./docs/wiring/6_dispenser_node.png)

![Dispense Module](./docs/wiring/7_dispense_module.png)

## Local Dev Setup
A unix-like host machine (Linux/MacOS) is required for development.

### Requirements
Follow the installation guide for [Devenv.sh](https://devenv.sh/getting-started/) then continue with the steps below.

### Steps
1. Create a dir to serve as the zephyr workspace. ie `mkdir vending_machine_workspace`
2. `cd` into the newly created dir and git clone this repo into it. 
3. `cd` into this cloned repo and exec `devenv shell` to enter the development shell.
4. Zephyr's west tool will automatically clone dependency modules into the workspace dir from step 1.
5. See the Makefile in the repo root for available commands.
