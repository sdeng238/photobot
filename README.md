# Photobot

Photobot is a self-contained tabletop photobooth that reimagines instant photography as a playful interaction with a machine. Its facial features double as functional components: press one cheek to initiate a photo session, watch the other cheek blink during the countdown, and the robot takes a photo through its open eye before printing it through its mouth. The name "Photobot" is a play on "photobooth", reflecting both the robot-shaped enclosure and the programmable hardware and software that bring it to life.

<img width="800" height="800" alt="IMG_68132-ezgif com-optimize" src="https://github.com/user-attachments/assets/36885edb-fb1c-44af-a866-2798c86246e8" />

## Requirements

### Software

- Arduino IDE 2.x
- ESP32 boards package by Espressif Systems
- CH340 USB-to-serial driver (if required)
- Onshape and UltiMaker Cura

The ESP32 board package includes the camera, image conversion, and BLE libraries used in this project. No additional Arduino libraries are required.

### Hardware

- [ESP32-CAM with OV2640 camera and ESP32-CAM-MB adapter](https://www.amazon.com/dp/B09TNVYSVJ)
- [MXW01 Bluetooth thermal printer](https://www.amazon.com/dp/B0CW17M8NT) and 56 mm thermal paper
- Half-size breadboard
- Momentary pushbutton with yellow cap
- 2 x Yellow LEDs
- 2 x 330 Ω resistor
- Male-to-female and male-to-male jumper wires
- Micro USB to USB-C cable

### Fabrication & Finishing Materials

- 3D printer and white PLA filament
- Sandpaper
- Fuchsia, violet, yellow, and black acrylic paint
- Sponge brush and small paintbrush
- Glue gun and glue sticks
- Painter's tape

## Setup

### Software

1. Download and install the [Arduino IDE](https://www.arduino.cc/en/software).
2. Follow the [Arduino-ESP32 installation guide](https://docs.espressif.com/projects/arduino-esp32/en/latest/installing.html) to add ESP32 board support.
3. Clone this repository and open `photobot/photobot.ino` in the Arduino IDE.
4. Attach the ESP32-CAM to the MB adapter and connect it to your computer.
5. Configure the following settings:
   - **Board:** AI Thinker ESP32-CAM
   - **Port:** The port connected to the MB adapter
   - **Serial Monitor:** 115200 baud
6. Turn on the MXW01 printer and ensure it is not connected to another device.
7. Compile and upload the sketch. 
8. Once uploaded, disconnect the USB cable and separate the two boards before proceeding with hardware assembly.

### Hardware

#### Circuit

For standalone operation, the ESP32-CAM and MB adapter are positioned separately inside the enclosure to allow access to the camera's GPIO pins and accommodate the USB port opening. Connect the two boards using four female-to-female jumper wires between their corresponding 5V, GND, U0R, and U0T pins.

Connect the components as shown:

<p align="center">
  <img src="https://github.com/user-attachments/assets/883a21f4-4236-4be6-8d31-2bc91d55bd71" width="400" alt="Fritzing Diagram">
</p>

#### 3D Printing

The enclosure was designed in Onshape as a winking robot head, with facial features serving both aesthetic and functional purposes. The open eye houses the camera, the cheeks house the shutter button and countdown LEDs, the mouth aligns with the printer outlet, and one ear provides access to USB power. A sliding rear panel was designed for paper replacement and maintenance.

1. Download and install [UltiMaker Cura](https://ultimaker.com/software/ultimaker-cura/).
2. Import the enclosure, decorative features, component mounts, and rear panel STL files from the `3d-cads/` folder.
3. Slice the models for white PLA, adding supports where needed. Print the shell with its front face down and the smaller components on their largest stable surfaces.
4. Transfer the sliced files to the 3D printer and print the parts.

> **Note:** The original shell print ran out of filament at approximately 80 mm of its planned 100 mm depth. The internal arrangement was adjusted to fit the shortened enclosure.

#### Assembly

1. Remove support material, sand down uneven surfaces, and paint the enclosure and decorative features. Leave the mounting surfaces free of paint for adhesion.
2. Position the printer upright with its paper outlet aligned with the mouth. Secure it using the rear support.
3. Place the breadboard on the bottom shelf inside the shell, aligning the button and LEDs with the cheek openings.
4. Position the ESP32-CAM with its lens aligned with the eye opening, ensuring that the camera ribbon cable rests without tension. Secure the MB adapter in its 3D-printed mount, aligning its USB port with the ear opening.
5. Attach the eye and cheek bezels, ears, wink, and antenna.
6. Attach the rear sliding rails and fit the rear panel.
7. Connect USB power to the MB adapter and press the shutter to start a photo session.

<p align="center">
  <img src="https://github.com/user-attachments/assets/2b6a340b-e217-4954-900e-0fbe841da9ab" width="400" alt="Assembly">
</p>

> **Note:** The 3D-printed mounts were secured to the enclosure with hot glue, with additional support provided by painter's tape where needed.
