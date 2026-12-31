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

### Day 2, Part 1 (Firmware, Soldering & First Light)

**5h 45m**

Last time I plugged the board in and nothing happened, cause there was no firmware on it. So I started by installing the Arduino IDE, the ESP32 board package and all the libraries (GFX, SSD1306, MPU6050 and DHT). I used Claude to help me with the setup. The ESP32 package alone took forever cause it unpacks a ton of files and my PC is a literal potato. It got stuck a few times, my mom closed the PC in the middle of the install, the lock screen froze so I had to restart it, and later it even died from low battery lol.

After all that I selected the XIAO_ESP32C3 board, checked that USB CDC On Boot was enabled and hit upload. The first compile took like 20 minutes, but it finally uploaded and the serial monitor said "MPU6050 not found", which means the code was actually running on the XIAO!

I wanted to test everything with just the pin headers first. I put the XIAO, OLED and MPU6050 on the PCB and plugged it in, but the display was completely blank. Turns out loose pins barely touch the holes, so there was no way around it, I had to solder.

<img src="assets/day2-before-soldering.jpg" alt="Modules sitting on the PCB before soldering" width="500" />

I started with the MPU6050. You have to heat the pin and the ring together and then feed the solder in, not melt it on the iron. My joints came out a lil round, and I also learned that you should not sit right above the solder smoke.

<img src="assets/day2-soldered-mpu6050.jpg" alt="Soldered MPU6050" width="500" />

Then I went for the OLED, and that one was a whole fight. The 2nd pin (VDD) wasn't coming through, and when I took the header out I saw that the hole was blocked. I tried to clear it but the solder clogged it even more, and at one point it was fully sealed. That's the power pin, so I couldn't just skip it. After struggling with it for a while I finally got it soldered, and then I did all the pins of the XIAO too.

<img src="assets/day2-soldered-oled.jpg" alt="Soldered OLED" width="500" />

I put everything back on the PCB, plugged it in, and the display was STILL not turning on. I seriously thought it was dead. I also got confused cause the board says SCL and the display says SCK, but it's just two names for the same pin. I checked the pins in the code and the traces in the PCB file too, and both were fine.

I don't have any jumper wires to test the display separately, so Claude helped me upload a small test program. It looks for the display and the MPU6050 every second, prints the result on my PC and lights up the whole screen if it finds the display. While it was running I pressed the modules sideways against the PCB, and the connection kept cutting in and out. Then the light on the MPU6050 turned on, and after that the display lit up too!!

<img src="assets/day2-display-lit.jpg" alt="The display lighting up for the first time" width="500" />

So all three modules work, and it was just the loose connection between the headers and the PCB the whole time.

Next I'll touch up the SCL joint on the MPU6050 since it looks a bit weak, and solder the modules to the PCB from underneath. Then I'll put the Starbie firmware back on, fix the tilt directions if needed (the MPU6050 is mounted upside down) and add the two switches. The RGB LED and the DHT11 will have to wait until the 330 ohm resistors and the sensor arrive.

### Day 2, Part 2 (Starbie 2.0)

**3h 40m**

I put the real Starbie code back on the board and the pet finally showed up on the screen! After that I got the two switches on, and the menu opened too. Only problem, everything was upside down, because the OLED sits with its pins at the bottom.

<img src="assets/day2-menu.webp" alt="The tilt menu showing upside down on the OLED" width="500" />

The back is not the prettiest, but it works. Also yes, it still says Half-Life on it.

<img src="assets/day2-back.webp" alt="The back of the Starbie PCB" width="500" />

The 330 ohm resistors still aren't here, so I just put 10k ones in the holes for now. My multimeter showed 9.91k, so they're fine. The RGB LED lit up green on the first try.

Then I used Claude to help me make the code way better. Starbie got a new face that blinks, a game called Star Catch where you tilt to catch falling stars, levels, a settings page, and tap and hold controls so the two buttons can do a lot more. The screen is the right way up now too.

<img src="assets/day2-new-face.webp" alt="Starbie with its new face on the screen" width="500" />

But the tilt didn't work at all, the game just said "NO TILT SENSOR". I thought I had put the MPU6050 in the wrong way, but the soldering was fine. Turns out my "MPU6050" isn't really an MPU6050. Its chip ID is 0x70, which is an MPU6500, and the library refuses to talk to it. So I removed the library and now the code reads the chip directly. After that it worked, and my high score is 47.

The feed animation didn't make any sense, it was just a jump with no food, so now a cookie drops in and Starbie eats it bite by bite. Play, pet and nap got their own animations too. Then I wanted real physics, so now Starbie rolls around when you tilt it, clashes into the walls when you shake it, and has a toy ball on the home screen. If you bonk it 10 times it gets angry and stomps around.

<img src="assets/day2-sleepy.webp" alt="Starbie feeling sleepy next to its toy ball" width="500" />

The LED only shows green right now, even when Starbie is sleepy and it should be blue. The LED and its resistors aren't soldered yet, they're just sitting in the holes, so it's probably loose pins again.

Next I'll solder the LED with the proper 330 ohm resistors and check all the colours. The DHT11 goes in when it arrives. I also just found out that the ESP32 has WiFi, so that might be next.

### Day 3 (Starbie Goes Online)

**4h**

So the ESP32 has WiFi, and I had to use it. First I had to clip the tiny antenna on, and it just would not go in, but it finally clicked. Then I used Claude to help me make a website for Starbie, [starbie.senvor.dev](https://starbie.senvor.dev). I can connect to it with Bluetooth or USB and feed it, play with it and make it say stuff. It also shows the time and the weather now, and if it's raining outside, it rains on its screen too.

Compiling on my potato PC took forever with all the WiFi stuff, so I made an installer with Claude that puts the code on Starbie straight from the browser. The first install finished, I unplugged it, plugged it back in, and the screen was just black. My PC kept connecting and disconnecting it every second too, I could hear the sound nonstop. Turns out the files were made for the wrong flash mode. Holding the tiny B button while plugging it in saved it.

Then the next install got stuck on "Preparing installation" forever. I thought it was my internet, but the tool just waits forever if the USB freezes, and never tells you. So I threw it out and made my own that shows every step, and that one worked.

After that I went a bit crazy with the features. The website now shows Starbie's real screen live:

<img src="assets/day3-live-screen.webp" alt="The website showing Starbie's real screen live over USB" width="600" />

It also has a tiny AI on the chip itself. You do a move 5 times, like a twist, and a small neural network learns it, and then that move feeds Starbie. No internet needed. Bluetooth can do everything too now, and it shows a 6-digit code on the screen the first time so nobody can steal my WiFi password.

The best part is that anyone can play with my real Starbie from anywhere. But when I turned that on, it was just stuck on "Going online". My WiFi was fine, the clock and the weather were working. The chip was most likely running out of memory, cause WiFi, Bluetooth and an encrypted connection together need almost all of it. I switched to a lighter connection, and then it said "Live"!! I wrote "Senvor was here" from the website and it worked.

<img src="assets/day3-visitor-page.webp" alt="The visitor page, live with the real Starbie" width="600" />

Visitors get their own yellow page with a diary of everything people did to Starbie. You can [play with mine here](https://starbie.senvor.dev/?pet=f1c981a7) if it's plugged in.

Next I'll solder the LED with the 330 ohm resistors and check the colours, and the DHT11 goes in when it arrives. Then Starbie is finally done.

### Day 4 (Starbie Grows Up)

**1h 45m**

The LED resistors and the DHT11 still haven't arrived, so instead of waiting I decided to max out the code. I used Claude to help me build all of this in one big update, 2.5.0.

Starbie grows up now. It starts as a baby, turns into the normal one at level 5 and gets a scarf at level 10. It also unlocks hats as it levels up: a bow, a cap, a party hat, a crown, a halo and a wizard hat. These are the new screens, drawn by the real code on my PC:

<img src="assets/day4-new-screens.webp" alt="Six new screens: baby Starbie being petted, a grown-up with a scarf, the level page, the night sky, a new year greeting and the alarm" width="700" />

I also added an alarm and a timer, which make Starbie jump around while the screen flashes. It has no speaker, so it's a silent alarm lol. At night the moon and stars come out and it starts yawning, and there are fireworks on days like New Year, Holi, Diwali and my birthday.

Visitors can play Star Catch on their page now, and the best 5 scores show up on the real Starbie. I can also let them see its real screen, but I left that off, cause it would show everyone my clock, weather and messages.

Starbie should also be able to update itself over WiFi now, so no more USB cable every time. The chip's memory is split in two halves for that, so if a new version crashes, the old one comes back. I haven't tested it for real yet, since there's no newer version to update to.

After installing it, Bluetooth said "Connected, but Starbie is not answering". Starbie itself was fine, I could still see it live over WiFi, so it was just the Bluetooth connection. Now the page reconnects by itself when that happens, and it worked again after that. Then I reached level 7 and got the party hat:

<img src="assets/day4-party-hat.webp" alt="The visitor page, live with the real Starbie in its party hat" width="600" />

I'm also thinking of adding a battery later. The PCB isn't designed for one, but the XIAO has a charger built in and battery pads on its underside, so it should work.

Next is still the LED with the 330 ohm resistors and the DHT11, whenever they decide to show up.

### Day 5 (Starbie Gets Moody)

**1h 45m**

Still no LED resistors and no DHT11, so I went back to the code. My friends said they found like 100 bugs, so I started hunting for bugs, made the code smaller and added a lot of new stuff.

The best one: if you keep feeding Starbie when it's full, it gets bigger with every bite, and the third one makes it explode. You lose a whole level and it floats around as a ghost for a minute. There's also a food menu now, it can get sick from too much junk food, it poops, and sometimes a UFO shows up.

Then it felt like too much, so I took some of it out again. It doesn't run away or puke anymore, and there are 8 badges instead of 16.

Getting back to Starbie also took way too many button presses, so I changed the buttons. Button 1 does things, Button 2 shows things, and every page closes by itself after 12 seconds.

I fixed a few things that annoyed me:

- It exploded the moment I pressed feed, before it even ate. Now it finishes the food first.
- It bonked from tiny movements, even when I just put it down. Now it needs a real shake.
- It almost never got angry. Now it does if you wake it up, poke it too much, shake it a lot or let it starve.

New in 2.7.0: a focus mode where it puts glasses on and studies with me, a water reminder, dreams while it naps, and moods that last until the next day. The screen on the website works like a touchscreen now too, so I can tap Starbie to pet it or swipe to throw it.

The new version passed all the tests on the PC, but I still have to try it on the real board.

<img src="assets/day5-new-screens.webp" alt="Six new screens: a swollen Starbie, the explosion, an angry Starbie, focus mode, the water reminder and a dream" width="700" />

The code is pretty much done now. I'm just waiting for the 330 ohm resistors and the DHT11, and then Starbie is finally finished.

### Day 6 (Starbie Is Done, Almost)

**30m**

So the Robu parcel with the 330 ohm resistors and the DHT11 got marked as "delivered" today. It never got delivered. Nobody called, nobody came, they just marked it and moved on. And this is the second time, my first order went the exact same way, which is why I had to reorder in the first place. Getting it sorted will take at least another week, and Forge closes on January 1st, so I'm done waiting.

I soldered the RGB LED with 10k resistors instead. They let a lot less current through, so the LED is dimmer, but honestly the 330s would have been bright af anyway. It looks good like this.

<img src="assets/day6-front.webp" alt="The finished Starbie board from the front, with the OLED, both switches, the XIAO ESP32-C3, the MPU-6050 and the RGB LED" width="600" />

<img src="assets/day6-back.webp" alt="The back of the finished Starbie board" width="600" />

I'm submitting Starbie without the DHT11. Its spot (U1) is still empty, so the stats page shows -- for temperature and humidity. Everything else works: the pet, the motion, the buttons, the website and the visitor page.

When the parcel finally shows up, I'll solder the DHT11 and swap the LED back to 330 ohm.

### Day 7 (Parts Delayed)

**2h**

So, the DHT11 and the resistors haven't arrived yet, so I'm sticking with the 10k resistors and submitting the project without them due to a delivery issue (the delivery driver marked my order as delivered without actually dropping it off, and it's currently being investigated). I also shot and edited the demo clips, which took me a while since it was pretty difficult.

<img src="assets/day7.webp" alt="Starbie powered on from the front, with the RGB LED lit" width="600" />
