# mini_vending_machine
A tabletop-sized vending machine with a touchscreen and moving retrieval basket.

Uniquely designed and built by hand with a combination of off-the-shelf and custom parts.
This included the following engineering aspects:
- Structural
- Mechanical
- Electrical
- Firmware

## Features
- Touchscreen input
- 2-axis moving retrieval basket
- RGB led lights
- 6 cubbies holding up to 4 items each

## Technical Highlights
- Distributed system w/ 3 independent submodules networked over CAN
- Zephyr RTOS on all MCUs
- LVGL graphics
- Includes a couple "hardware hacked" modules, specifically the MCP2515 boards and the RGB led strip
- Most physical (non-electical) parts are custom 3D prints I designed specifically for this project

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
