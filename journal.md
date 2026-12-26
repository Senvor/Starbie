# Starbie Journal

A tiny motion-controlled digital pet with RGB mood lighting, basically a pocket-sized Tamagotchi. Totally not a Starboy.

## Design Journal

### Day 1 (Schematic)

**3h** · [Timelapse](https://lookout.hackclub.com/api/media/43eafa3d-5137-4e1c-9535-d2d97ccbf592/video.mp4)

I started by creating the files of my project, then I opened the schematic editor but it froze cause my PC is bad. I went on slack for a while to research then I edited the schematic sheet data and entered my project info, after that I opened the tutorial page and started following it. The tutorial had provided their own symbols, which I tried to import but couldn't, then I went on youtube to find a tutorial and found one. After that I successfully(took a few mins) imported the symbol in my schematic editor then start by adding ESP32 C3 microcontroller, I didn't know how to block a pin so, I googled it, blocked the pins and after that I added the button symbols, took a few tries cause it was crashing, and after that I added a OLED screen and at last I arranged all the schematics.

### Day 2 (Footprints)

**2h** · [Timelapse](https://lookout.hackclub.com/api/media/08dab700-1d0b-4316-9f0b-ef5bc7694057/video.mp4)

First of all, I opened my project and added an RGB light symbol to my schematic, arranging it with all the other symbols. I went to the tutorial page to see how  to assign symbols to footprints, then opened the footprint assigning tool but, I couldn't find the imported symbols there. After searching KiCad a little bit, I found the footprint editor and remembered that I had imported the symbols, but not the footprints.

I imported the footprints and restarted the footprint assignment tool. Then I noticed that my resistor wasn't labeled * 10k * as shown in the tutorial page. I researched how to change the value, and it turns out I just had to double-click and change the value. I did that and started the footprint assignment tool again.

This time, I assigned all the symbols to their respective footprints, including the RGB light I added on my own. Finally, I opened the board editor, but the footprints weren't loading. I will fix it tomorrow.

### Day 3 (PCB Import)

**3h 12m** · [Timelapse](https://lookout.hackclub.com/api/media/33465ac4-637d-49b1-b3d2-b421f227ed1c/video.mp4)

I opened the board editor, but I couldn't find the "import from schematic" button. After searching for a while, I found it, but it wasn't working. I Googled why it wasn't working and found out that you have to open the KiCad project manager to import it. Then I remembered that I had to make the RGB work, too. I started adding the resistors, but I got stuck, so I opened ChatGPT for help, and it guided me through all the necessary components.

After that, I assigned the symbols to their respective footprints, imported the schematic into the PCB editor, and started making a starbie. I arranged the electronics inside it, but when I opened the 3D view, the board wasn't cut. It told me to run a DRC. I ran it and found a few errors, mainly overlapping edge-cut lines. After I fixed them, I opened the 3D viewer again, and it worked. Tomorrow, I will work on the firmware.

### Day 4 (Star PCB Routing)

**2h 36m** · [Timelapse](https://lookout.hackclub.com/api/media/e78f50ac-6b59-411c-8b1b-750112262d10/video.mp4)

I opened the PCB editor and improved the star design to make it look even better. After that, I arranged the components inside the star, then I started routing them. I got stuck multiple times cause I didn't know that the via feature existed. I was trying to route them all with just the front Cu layer. After failing multiple times, I Googled to see if a feature like that exists, but that dumb search didn't tell me anything good. Then I did some research on my phone really quick, found the solution, the "V" (via) thing, and started routing my board from scratch.

I went on the Hack Club brand website and downloaded some HC theme stuff that I can use on my board. I Googled cat doodles but didn't like any of em, so I got one from ChatGPT. Later on I dropped that idea too cause it looked bad. Instead, I added a plain text "Starbie" in a playful font, added some Half-Life branding, did some arranging, and that's all for today.

### Day 5 (Firmware & BOM)

**3h** · [Timelapse](https://lookout.hackclub.com/api/media/bfb29fa3-b61a-4168-83c3-51d52741d212/video.mp4)

I started by installing all the essential libraries and stuff, then after installation was done, I opened the firmware file and edited it a little bit according to the tutorial and coded my own RGB LED (the thing I added other than the tutorial). I did some thing off cam too like adding BOM - it was the most painful task in this project because one provider doesn't have all the materials, so I had to find the materials everywhere. It took me like 3 business days to complete the BOM properly and then I added the README.md file and explained my project it took me around 10 mins. At last I submitted the project but got returned so I did the changes they asked for like a 15 hours progress reel, adding more context to the readme and this journal.

### Day 6 (LED Swap)

**1h 20m** · [Timelapse](https://lookout.hackclub.com/api/media/054f3b15-5aa9-4dfa-a794-9c4e95307e9e/video.mp4)

I started by replacing the old RGB LED symbol in my schematic with a new one that's actually available on the market. Then I opened the project manager since I had to update the PCB too, which took some time because my PC is a literal potato. After that, I opened JLCPCB to update my project files, but it looks like you have to contact support to get the option to replace a file. So I reached out and chatted a little bit with support.

## Build Journal

### Day 1 (PCB Arrived)

**1h**

<img src="assets/pcb-arrived.jpg" alt="Starbie PCB with the XIAO ESP32-C3, MPU-6050 and LED fitted on pin headers" width="500" />

Finally, the PCBs arrived! The delivery was a whole mess since the courier dropped them at the wrong place first, but they finally made it to my house.

I assembled the board with the pin headers and plugged it in, but nothing happened. That's kinda expected for now though, because I haven't flashed the firmware yet and some parts still haven't arrived, mainly the 330 ohm resistors and the DHT11 sensor.

Once they show up, I'll solder everything in, push the code and test if everything works properly. I can't fully lock in on the project right now since I have a lot of school notes pending 😭, but I'll get back to it as soon as the parts arrive.

### Day 2 (Firmware, Soldering & First Light)

**5h 45m** (total, including installs, PC restarts and breaks)

**Getting the firmware on**

Last time I plugged the board in and nothing happened, cause there was no firmware on it. So I started by installing the Arduino IDE, the ESP32 board package and all the libraries (GFX, SSD1306, MPU6050 and DHT). I used Claude to help me with the setup. The ESP32 package alone took forever cause it unpacks a ton of files and my PC is a literal potato. It got stuck a few times, my mom closed the PC in the middle of the install, the lock screen froze so I had to restart it, and later it even died from low battery lol.

After all that I selected the XIAO_ESP32C3 board, checked that USB CDC On Boot was enabled and hit upload. The first compile took like 20 minutes, but it finally uploaded and the serial monitor said "MPU6050 not found", which means the code was actually running on the XIAO!

**Testing without solder (didn't work)**

I wanted to test everything with just the pin headers first. I put the XIAO, OLED and MPU6050 on the PCB and plugged it in, but the display was completely blank. Turns out loose pins barely touch the holes, so there was no way around it, I had to solder.

<img src="assets/day2-before-soldering.jpg" alt="Modules sitting on the PCB before soldering" width="500" />

**Soldering**

I started with the MPU6050. You have to heat the pin and the ring together and then feed the solder in, not melt it on the iron. My joints came out a lil round, and I also learned that you should not sit right above the solder smoke.

<img src="assets/day2-soldered-mpu6050.jpg" alt="Soldered MPU6050" width="500" />

Then I went for the OLED, and that one was a whole fight. The 2nd pin (VDD) wasn't coming through, and when I took the header out I saw that the hole was blocked. I tried to clear it but the solder clogged it even more, and at one point it was fully sealed. That's the power pin, so I couldn't just skip it. After struggling with it for a while I finally got it soldered, and then I did all the pins of the XIAO too.

<img src="assets/day2-soldered-oled.jpg" alt="Soldered OLED" width="500" />

**Debugging the display**

I put everything back on the PCB, plugged it in, and the display was STILL not turning on. I seriously thought it was dead. I also got confused cause the board says SCL and the display says SCK, but it's just two names for the same pin. We checked the pins in the code and the traces in the PCB file too, and both were fine.

I don't have any jumper wires to test the display separately, so Claude helped me upload a small test program. It looks for the display and the MPU6050 every second, prints the result on my PC and lights up the whole screen if it finds the display. While it was running I pressed the modules sideways against the PCB, and the connection kept cutting in and out. Then the light on the MPU6050 turned on, and after that the display lit up too!!

<img src="assets/day2-display-lit.jpg" alt="The display lighting up for the first time" width="500" />

So all three modules work, and it was just the loose connection between the headers and the PCB the whole time.

**What's next**

- Touch up the SCL joint on the MPU6050, it looks a bit weak
- Solder the modules to the PCB from underneath
- Put the Starbie firmware back on and fix the tilt directions if needed, since the MPU6050 is mounted upside down
- Add the two switches
- Solder the RGB LED and the DHT11 once the 330 ohm resistors and the sensor arrive
