# Mini Vending Machine
A tabletop-sized vending machine with a touchscreen and moving retrieval basket.

Watch the demo & build montage footage on youtube! 👇

[![Mini Vending Machine Video](https://img.youtube.com/vi/BVjCkltULwU/maxresdefault.jpg)](https://www.youtube.com/watch?v=BVjCkltULwU)

## Features
- Touchscreen input
- 2-axis moving retrieval basket
- RGB led lights
- 6 cubbies holding up to 4 items each

## Technical Highlights
- Distributed system w/ 3 independent submodules networked over CAN
- [Zephyr RTOS](https://docs.zephyrproject.org/latest/introduction/index.html) on all MCUs (an ESP32S3 for the controller + 2 STM32F411's for gantry and dispenser respectively)
- [LVGL graphics](https://lvgl.io/)
- Includes a couple "hardware hacked" modules, specifically the MCP2515 boards and the RGB led strip
- Most physical (non-electical) parts are custom 3D prints I designed specifically for this project

## Schematics
![Mini Vending Machine](./docs/wiring/1_mini_vending_machine.svg)

![Controller Node](./docs/wiring/2_controller_node.svg)

![Gantry Node](./docs/wiring/3_gantry_node.svg)

![Stepper Module](./docs/wiring/4_stepper_module.svg)

![Modified Can Module](./docs/wiring/5_modified_can_module.svg)

![Dispenser Node](./docs/wiring/6_dispenser_node.svg)

## Hardware / Parts
See the off-the-shelf parts list 👉 [here](./docs/parts_list.md)  
And the custom 3d parts 👉 [here](./docs/3d/custom_parts.md)

## Local Dev Setup
A unix-like host machine (Linux/MacOS) is required for development.

### Requirements
[Devenv.sh](https://devenv.sh/getting-started/) is the only direct dependency.
See steps below.

### Steps
1. Before cloning the repo, first create a workspace dir ie `mkdir workspace`
2. `cd` into the newly created dir and git clone this repo there.
3. Ensure nix package manager and devenv is installed, then exec `devenv shell` to enter the development shell.
4. See the Makefile in the repo root for available commands.
