<div align="center">

# Starbie

**A tiny motion-controlled digital pet, basically a desktop Tamagotchi. Totally not a Starboy.**

A star-shaped PCB pet you tilt, shake and feed, with an OLED face, a mood LED and two clicky switches.

![Hackatime](https://hackatime.hackclub.com/api/v1/badge/U0B4TE3MN1G/Senvor/Starbie)

**[Play with mine](https://starbie.senvor.dev/?pet=f1c981a7)** · **[Remote](https://starbie.senvor.dev/)** · **[Install](https://starbie.senvor.dev/install/)** · **[About](https://senvor.dev/projects/starbie/)** · **[Build journal](journal.md)**

<!-- VIDEO: YouTube demo link -->
**Demo video:** coming soon

<!-- PHOTO: finished Starbie, front (hero photo) -->
*(photo of the finished build coming soon)*

<img src="assets/render.png" alt="Starbie 3D render with all parts mounted" width="800" />

</div>

---

## What is it?

Starbie is a small interactive device built around the XIAO ESP32-C3. It uses a bunch of sensors and other components to make it actually do stuff.

Some of the things packed into it:

- **Movement detection** using the MPU6050, so you steer the menu by tilting and play by shaking
- **Temperature and humidity** readings from the DHT11
- **An OLED display** for the pet, the menu and the stats
- **An RGB LED** that shows the pet's mood
- **Two mechanical switches** (Gateron Milky Yellow Pro with Cherry-style keycaps) for input
- **Stats saved to flash**, so your pet remembers you after a reset

It's my build project for [Hack Club Forge](https://forge.hackclub.com/projects/5444). Everything you need to make your own is in this repo: the KiCad files, the gerbers, the BOM and the firmware.

## Why I Built It

I made Starbie for [HalfLife](https://halflife.hackclub.com), following their Week 1 PCB design tutorial.

Since this is my second hardware project, I wanted to build something a bit more interesting than my first one. Starbie is a tiny motion-controlled digital pet, basically a desktop Tamagotchi (totally not a Starboy).

And yeah, I'm also trying to get that 3D printer prize lol. HalfLife gives me a reason to actually design, build and document my projects instead of leaving them as ideas.

In the end I submitted it to [Forge](https://forge.hackclub.com) instead, because I liked it more.

## Features

- **Tilt menu**: tilt Starbie to pick NAP, PLAY, FEED or PET, then press Button 1 to confirm.
- **Real physics**: Starbie rolls when you tilt it, flies around and bonks the walls when you shake it, and gets angry if you overdo it.
- **Focus mode and water reminders**: it studies with you, and reminds you to drink.
- **Moods and dreams**: it remembers how you treated it yesterday, and dreams while it naps.
- **Star Catch**: a tilt game where you catch falling stars, with your best score saved.
- **Levels and hats**: XP from playing, a baby and grown-up look, and six hats to unlock.
- **Teach it your moves**: a tiny neural network on the ESP32-C3 learns a move you make up and links it to an action.
- **Overfeed it and it explodes**: 4 foods, a ghost, sickness, poop, and random visits from a UFO.
- **8 badges** to find.
- **Mood LED**: the RGB LED shows if Starbie is hungry, tired, bored or happy.
- **Nights and special days**: moon and stars at night, fireworks on special days and your birthday.
- **Alarm and timer** set from the remote page.
- **Phone remote**: a web page that talks to Starbie over Bluetooth or USB, with clock, weather and its real screen live.
- **Online play**: share a link and anyone can feed and play with your Starbie, with a visitor diary and top scores.
- **Updates over Wi-Fi** from the remote page, and a browser installer so you don't need the Arduino IDE.

<div align="center">
  <img src="assets/day3-visitor-page.webp" alt="The visitor page, live with the real Starbie" width="600" />
  <br/>
  <i>The visitor page, live with the real Starbie.</i>
</div>

## Hardware

### The Schematic

The schematic was made in KiCad and shows how all the components are connected to the XIAO ESP32-C3.

<div align="center">
<img src="assets/schematic.png" alt="Schematic" width="700">
</div>

### The PCB Design

I designed the board using KiCad, with a custom shape and footprints for the components.

<div align="center">
  <img src="assets/PCB.png" alt="Starbie PCB layout in KiCad" width="700" />
</div>

### Design files

| File | What it is |
|---|---|
| [pcb/Starbie.kicad_pro](pcb/Starbie.kicad_pro) | KiCad project, open this one |
| [pcb/Starbie.kicad_sch](pcb/Starbie.kicad_sch) | Schematic (editable source) |
| [pcb/Starbie.kicad_pcb](pcb/Starbie.kicad_pcb) | PCB layout (editable source) |
| [output files/Starbie.zip](output%20files/Starbie.zip) | Gerbers and drill files, ready to send to a PCB maker |
| [BOM.csv](BOM.csv) | Bill of materials |
| [Starbie.ino](Starbie.ino) | The firmware |
| [partitions.csv](partitions.csv) | Flash layout the firmware uses |

`Starbie.zip` has the copper, mask, paste and silkscreen layers for both sides, the edge cuts, the job file and the plated and non-plated drill files.

### Wiring (pins)

| Part | XIAO pin | ESP32-C3 GPIO |
|---|---|---|
| OLED + MPU6050 SDA | D5 | 7 |
| OLED + MPU6050 SCL | D4 | 6 |
| DHT11 data | D1 | 3 |
| Button 1 | D2 | 4 |
| Button 2 | D3 | 5 |
| LED red | D0 | 2 |
| LED green | D6 | 21 |
| LED blue | D7 | 20 |

The RGB LED is common anode (tied to 3.3V), so the firmware uses inverted PWM: 0 is fully on and 255 is off. The OLED is expected at I2C address `0x3C` and the MPU6050 at `0x68` or `0x69`. The firmware reads the MPU6050 directly, so boards with a compatible clone chip work too.

### Fabrication

Here's the final manufacturing quote and preview from Robu before it becomes reality:

<div align="center">
    <img src="assets/Robu.png" alt="Robu" width="800"/>
</div>

## Bill Of Materials

Also in [BOM.csv](BOM.csv). Grouped by supplier. Subtotals exclude shipping. StacksKB prices are what was actually charged (₹ converted at the payment rate, 1 INR = $0.01167).

| Item | Qty | Supplier | Cost/item | Total Cost | Link |
|---|---:|---|---:|---:|---|
| XIAO ESP32-C3 (pin headers included) | 1 | hubtronics | $7.17 | $7.17 | https://hubtronics.in/seeed-studio-xiao-esp32c3 |
| MPU-6050 GY-521 (pin headers included) | 1 | hubtronics | $2.00 | $2.00 | https://hubtronics.in/gy-521-mpu-6050-gyro-accelerometer-module |
| 5mm RGB LED, 4-leg (pack of 5) | 1 | hubtronics | $0.32 | $0.32 | https://hubtronics.in/5mm-rgb-led-4-legs |
| 0.96-inch I2C OLED, white (pin headers included) | 1 | hubtronics | $1.78 | $1.78 | https://hubtronics.in/0.96inch-i2c-4pin-oled-module-white |
| 10kΩ, 0.25W 1% metal film resistor (pack of 10) | 1 | hubtronics | $0.16 | $0.16 | https://hubtronics.in/mfr-10k-ohms |
| **Hubtronics subtotal** | | | | **$11.43** | |
| 330Ω, 1/8W resistor (pack of 42) | 1 | robu | $0.11 | $0.11 | https://robu.in/product/330-ohm-1-8w-through-hole-resistor-pack-of-5000/ |
| DHT11 temperature and humidity sensor | 1 | robu | $1.57 | $1.57 | https://robu.in/product/dht-11-digital-temperature-and-humidity-sensor/ |
| Custom Starbie PCB | 1 | robu | $20.05 | $20.05 | https://robu.in/product/online-pcb-manufacturing-service/ |
| **Robu subtotal** | | | | **$21.73** | |
| Numpad+ keycaps, Black Gradient | 1 | stackskb | $1.17 | $1.17 | https://stackskb.com/store/numpad-keycaps |
| Gateron KS-3X1 Milky Yellow Pro 5-pin switches (pack of 10) | 1 | stackskb | $2.22 | $2.22 | https://stackskb.com/store/gateron-ks-3x1p-pro-yellows/ |
| **StacksKB subtotal** | | | | **$3.39** | |
| StacksKB shipping (Standard) | 1 | stackskb | $1.52 | $1.52 | |
| Other shipping (Hubtronics + Robu) | 1 | | | $2.38 | |
| **Grand total** | | | | **$40.45** | |

## How to build it

### 1. Order the PCB

Upload [output files/Starbie.zip](output%20files/Starbie.zip) to a PCB maker. I got mine made through Robu's online PCB service (it's in the BOM).

### 2. Get the parts

Everything is in the [Bill Of Materials](#bill-of-materials). One shop didn't have it all, so I bought from Hubtronics, Robu and StacksKB. The XIAO ESP32-C3 also needs its small clip-on antenna for Wi-Fi and Bluetooth.

### 3. Solder it

1. Solder the MPU6050, the OLED and the XIAO to the board. Don't just push them onto pin headers and hope, loose pins barely touch the holes and the display stays blank.
2. Heat the pin and the ring together, then feed the solder in. Don't melt it on the iron, and don't sit right above the smoke.
3. Solder the two switches and put the keycaps on.
4. Solder the RGB LED with the 330Ω resistors, and the DHT11 with the 10kΩ resistor. Check the [schematic](assets/schematic.png) for which one goes where.
5. Clip the antenna onto the XIAO.

### 4. Flash the firmware

**The easy way:** open [starbie.senvor.dev/install](https://starbie.senvor.dev/install/) in Chrome or Edge on a computer, plug Starbie in by USB and follow the steps. If it can't connect, unplug the USB cable, hold the tiny **B** button on the XIAO, plug it back in while holding B, count to 3, then let go. The install carries on by itself.

**With the Arduino IDE:** the firmware is one file, `Starbie.ino`.

1. Open `Starbie.ino` in the [Arduino IDE](https://www.arduino.cc/en/software) with ESP32 board support installed, and pick the **Seeed XIAO ESP32-C3** board.
   Also set **Tools > USB CDC On Boot** to **Enabled**, since the green and blue LED pins (D6, D7) are also the serial pins.
   Then set **Tools > Partition Scheme** to **No OTA (2MB APP/2MB SPIFFS)**, because the code with Wi-Fi and Bluetooth is too big for the default one. The real layout comes from `partitions.csv` next to the code: two places of 1.9 MB, so that Starbie can update itself over Wi-Fi. You need version 4 or newer of the ESP32 boards package.
2. Install these libraries from **Sketch > Include Library > Manage Libraries** (click **Install All** when it asks about dependencies):
   - Adafruit GFX Library
   - Adafruit SSD1306
   - DHT sensor library
3. Change anything you want in the **BEGINNER SETTINGS** section at the top (pins, starting stats, tilt directions, the pet sprite).
4. Upload.

Want a fresh pet? Set `RESET_SAVED_PET_ON_BOOT` to `true`, upload once, then set it back to `false`.

### 5. Connect the remote

Open [starbie.senvor.dev](https://starbie.senvor.dev) and connect by USB or Bluetooth. From there you can set up Wi-Fi, the clock, weather and online play. More about it below.

## Build

These are from the build so far. The full story, with timelapses, is in the [build journal](journal.md).

<div align="center">
  <img src="assets/pcb-arrived.jpg" alt="Starbie PCB with the XIAO ESP32-C3, MPU-6050 and LED fitted on pin headers" width="500" />
  <br/>
  <i>The PCBs arrived.</i>
  <br/><br/>
  <img src="assets/day2-soldered-oled.jpg" alt="Soldered OLED" width="500" />
  <br/>
  <i>The OLED, after a whole fight with a blocked hole.</i>
  <br/><br/>
  <img src="assets/day2-back.webp" alt="The back of the Starbie PCB" width="500" />
  <br/>
  <i>The back. Not the prettiest, but it works.</i>
</div>

<!-- PHOTO: finished Starbie, front, switched on -->
*(photo of the finished build coming soon)*

<!-- PHOTO: finished Starbie, back -->
*(photo of the back of the finished build coming soon)*

<!-- PHOTO: finished Starbie in hand, showing the mood LED -->
*(photo of Starbie in use coming soon)*

## How to use

The firmware is written for the XIAO ESP32-C3 and handles Starbie's sensors, display, RGB LED and buttons. It reads movement data from the MPU6050 and temperature and humidity from the DHT11, with the OLED used to display information.

### Buttons

**Button 1 does things, and Button 2 shows things.** Each one also does something else when you hold it.

| Where you are | Tap Button 1 (SW1) | Hold Button 1 | Tap Button 2 (SW2) | Hold Button 2 |
|---|---|---|---|---|
| Pet | Open the pet menu | Open the fun menu | Stats | Settings |
| Pet menu | Confirm the choice | Teach a move for the choice | Back to the pet | Back to the pet |
| Fun menu | Confirm the choice | - | Back to the pet | Back to the pet |
| Stats | Back to the pet | - | Level | Back to the pet |
| Level | Try on the next hat | - | Back to the pet | Back to the pet |
| Badges | Look at the next badge | - | Back to the pet | Back to the pet |
| Star Catch | Play again (after game over) | - | Back to the pet | Back to the pet |
| Settings | Change the value | - | Next setting | Back to the pet |
| Focus | - | - | - | Stop |
| Alarm, timer or water reminder | Stop it | - | Stop it | - |

- **Pages close by themselves** after 12 seconds, so Starbie always comes back.
- **Both buttons together** turn the screen off. Once it has been lying still for 3 seconds, picking it up wakes it. Any button does too.
- **Shake** Starbie on the pet screen to play with it.

Both buttons are debounced in software (30 ms), and a hold is 0.7 seconds.

### Star Catch

Hold **Button 1** and tilt right to **STARS**, then press Button 1. Tilt Starbie to slide the basket and catch the falling stars. They get faster with every catch, and three misses end the round. Finishing a round gives joy and XP but costs 5 energy, and your best score is saved.

### Levels

Every menu action gives 2 XP and every star you catch gives 1 XP. Each level takes 25 XP. Your level, XP and best score are on the second stats page.

Starbie grows up too. It's a baby until level 5, and from level 10 it's a grown-up with a scarf. It also gets hats: a bow at level 3, a cap at 5, a party hat at 7, a crown at 10, a halo at 15 and a wizard hat at 20. Tap Button 1 on the level page to try them on, or pick one on the remote page.

### Nights and special days

Once Starbie knows the time, the moon and stars come out from 22:00 to 6:00, it walks slower and yawns, and the LED dims. On special days like New Year, Holi, Diwali and your birthday (set it on the remote page) there are fireworks. The list is `SPECIAL_DAYS` at the top of `Starbie.ino`.

### Alarm and timer

Set them on the remote page. Starbie jumps and the screen flashes for up to 3 minutes, until you press a button or shake it. There is no speaker, so it makes no sound. The alarm needs Wi-Fi to know the time. The timer doesn't, but it's forgotten if the power goes out.

### Teach it your moves

Starbie can learn moves that you make up, with a tiny neural network that runs and learns on the ESP32-C3 itself.

1. Open the menu, tilt to an action and **hold Button 1**. You can also start from the [remote page](https://starbie.senvor.dev).
2. Hold still for a moment, then do your move. Do it 5 times, and stop after each one.
3. Wait a few seconds while it learns. From then on, doing that move on the pet screen does that action.

Each action can have one move, of up to 2 seconds. The motion sensor's acceleration and turning become 73 numbers, which go through 16 neurons to 5 answers: one for each action, and "none of these". Your 5 examples are varied a little to make more, and invented wrong moves teach it what to ignore. The examples are saved on the board, and it learns from them again each time it's switched on.

### Settings

| Setting | Choices | What it does |
|---|---|---|
| BRIGHT | LOW, MID, MAX | Screen brightness |
| SLEEP | OFF, 1 MIN, 5 MIN | Turns the screen off when nothing happens |
| NEEDS | OFF, ON | When ON, every stat drops by 1 every 5 minutes, so Starbie needs looking after |
| LIGHT | OFF, ON | The mood LED |
| BLUETOOTH | OFF, ON | Lets a phone or computer connect without a cable |
| ONLINE | OFF, ON | Lets anyone with your link play with Starbie over the internet |

### Phone remote, clock and weather

[starbie.senvor.dev](https://starbie.senvor.dev) is a remote for Starbie. The page is in the `docs` folder and needs no server or account. You can also [install the ready-made code](https://starbie.senvor.dev/install/) from Chrome or Edge on a computer, without the Arduino IDE.

- **On an Android phone**, open it in Chrome and connect by Bluetooth. You can feed, pet, play, shake and make Starbie say something.
- **On a computer**, open it in Chrome or Edge and connect by USB. Close the Arduino Serial Monitor first, since only one program can use the port.
- **The real screen:** once connected by USB or Bluetooth, the page shows what is really on Starbie's screen, live. Online visitors see an animated Starbie instead, unless you tick "Let them see its real screen". That makes your clock, weather and messages public too.
- **A touchscreen:** connected by USB or Bluetooth, the screen on the page works like a touchscreen. Tap Starbie to pet it, hold it for the menu, swipe it to throw it, tap the floor to send it there, kick the ball, tap the poop to clean it, and tap anything in the menus. For Star Catch, drag your finger.
- **Its buttons and settings:** press the real Button 1 and Button 2 from the page, and change the brightness, sleep time, mood light and needs.
- **Clock and weather:** connect by USB or Bluetooth, then enter your Wi-Fi name, password and city. The password is saved on the board only and is never in this repo. Over Bluetooth, the firmware only takes it from a phone or computer that was paired with the 6-digit code on Starbie's screen, so it's always encrypted. The home screen then shows the time and the weather, and when it rains or snows outside, it does on the screen too.

- **Let anyone play:** with Wi-Fi set up, tick "Let anyone online play with my Starbie" on the page and share the link it shows. The link opens a separate, simpler page for playing. Visitors can feed, play, pet, nap, shake and write up to 20 letters on its screen, one thing every few seconds. A simple filter stops the worst words, links and phone numbers, but it can't catch everything. They also see how many people are there, each other's reactions, and Starbie's diary: the last 100 things that visitors did. They can't change settings, or see your Wi-Fi.
- **Top visitors:** visitors can play Star Catch on their page. The best 5 scores are saved on Starbie and shown on its own screen, after the level page. The game runs in the visitor's browser, so somebody who knows how could send a fake score. You can clear the list on the remote page.
- **Updates over Wi-Fi:** when there's a new version, the remote page shows an **Update now** button. Starbie downloads it from starbie.senvor.dev over a secure connection, checks it, and restarts. Everything it learned stays. If a new version crashes right after it starts, the old one comes back.

Online play goes through a free public message server (HiveMQ), so treat everything Starbie sends there as public: its stats, its mood and whether it's switched on. It's off until you turn it on. Playing over Bluetooth needs no code, so anyone nearby could feed your pet. Changing Wi-Fi or online play and pressing its buttons does need the code. Turn BLUETOOTH off if you don't want that. Weather data comes from [Open-Meteo](https://open-meteo.com/). The XIAO needs its small clip-on antenna for all of this.

### Tilt menu

1. Press **Button 1** to open the menu. The way you are holding Starbie at that moment becomes the centre.
2. Tilt Starbie. The MPU6050 accelerometer moves a ball around the screen. The screen is split into four sectors by two diagonal lines: **NAP** (top), **PLAY** (right), **FEED** (bottom) and **PET** (left).
3. The sector in the direction you tilt is highlighted. A small dead zone in the middle means nothing is highlighted until you tilt past it.
4. Press **Button 1** again to confirm. If nothing is highlighted, nothing happens and the menu stays open.
5. Tapping **Button 2** while the menu is open leaves the menu without choosing anything.

Holding **Button 1** opens the fun menu instead: **FOCUS** (top), **STARS** (right), **BADGES** (bottom) and **TOP 5** (left), the best visitors at Star Catch.

**FEED** opens a second menu with **COOKIE** (top), **CAKE** (right), **APPLE** (bottom) and **CHILLI** (left). However you hold Starbie at that moment becomes the new centre. While Starbie is sick, **MEDS** takes the cake's place. While there is poop on the floor, PET turns into **CLEAN**.

Which physical tilt direction moves the ball to which sector depends on how the MPU6050 is mounted. If the ball moves the wrong way, change `SWAP_MPU_AXES`, `MENU_X_DIRECTION` or `MENU_Y_DIRECTION` at the top of `Starbie.ino`. If the picture is upside down, change `SCREEN_ROTATION`.

Each action changes the pet's three stats (each stays between 0 and 100):

| Action | Joy | Energy | Fullness | What you see |
|---|---|---|---|---|
| NAP | +1 | +18 | −4 | A yawn, then 48 seconds asleep under a blanket, with floating Zs and a moon |
| PLAY | +12 | −9 | −5 | Starbie chases a bouncing ball, jumps over it and bounces it on its head |
| COOKIE | +3 | +2 | +18 | Starbie eats it bite by bite, then hops happily |
| CAKE | +12 | +2 | +30 | The same, but with a candle |
| APPLE | +2 | +6 | +10 | The healthy one. It makes Starbie forget all the junk food |
| CHILLI | +8 | +15 | +8 | Starbie breathes fire |
| PET | +7 | 0 | 0 | A hand strokes Starbie's head while hearts float up |

**Tilt:** the home screen has real physics. Tilt Starbie about 30 degrees for a moment and it slides off its feet and rolls to whichever side is down, then stands up again when you hold it level. A toy ball lies around too: it rolls with the tilt, bounces off the walls and off Starbie, and gets kicked when Starbie walks into it.

**Shake:** on the pet screen, a real shake (to and fro, so not the knock of putting it down) gives +5 joy, −2 energy and −1 fullness, wakes a sleeping pet, and has a 0.65 second cooldown. Starbie also goes flying: it falls towards whichever side is really down, bounces off the walls, spins when it rubs along them, counts its bonks, and ends up dizzy. The `PHYSICS_` settings at the top of `Starbie.ino` change how wild it is. Shaking does nothing while the menu or stats screen is open.

Stats are saved to flash after every action and every shake, so Starbie remembers them after a reset. Stats only drain over time if you turn NEEDS on in the settings.

### Focus and water

**Focus:** hold Button 1 and tilt up, or pick your own time on the remote page. Starbie puts its glasses on and reads for 25 minutes while you study. Pick it up and it gets mad. You get 10 XP at the end, and 5 more if you left it alone. Visitors can't disturb you.

**Water:** every hour between 8:00 and 22:00, Starbie asks you to drink something. Have a glass, then press any button. It counts them for the day. Change how often it asks, or turn it off, on the remote page.

### Moods and dreams

**It gets angry** when you

- bonk it 6 times in one go, shake it 3 times in 25 seconds, or hold it upside down
- wake it from its nap
- pet it or play with it 6 times within 30 seconds
- let it starve, get very bored, or leave 3 poops on the floor

It stomps around with steam coming out for 20 seconds and won't play or nap. Pet it or feed it to be forgiven.

**It remembers how you treat it.** Be nice all day and it's cheerful the whole next day. Be mean and it wakes up grumpy, until you do 5 nice things. This needs the clock.

**It dreams** while it naps, about cookies, flying, you, aliens, being a fish, or a nightmare, and tells you about it when it wakes up.

### What can go wrong

- **It explodes.** Feed it when it's already 100% full and it gets bigger with every bite. The third meal is one too many: it eats it all, swells up and explodes. It loses a whole level, and floats around as a ghost for a minute. Online visitors can't make this happen.
- **It gets sick** from 5 cookies or cakes without an apple in between. It loses joy and energy and won't play until you give it MEDS.
- **It poops** a while after a meal, and gets sadder until you clean up.

Every few minutes something nice can happen too: a UFO borrows it, a butterfly comes by, or a gift lands. All the numbers are at the top of `Starbie.ino`.

### Badges

There are 8 badges to find. Hold Button 1 and tilt down to see them, or look on the remote page.

### Status LED

The RGB LED shows Starbie's mood. The firmware checks the stats in this order and shows the first one that matches:

| Colour | Condition | Meaning |
|---|---|---|
| Yellow | Fullness is 25 or below | Hungry |
| Blue | Energy is 25 or below | Tired |
| Red | Joy is 25 or below | Needs play |
| Sickly green | It's sick | Needs medicine |
| Green | None of the above (all three stats are above 25) | Happy |

If more than one stat is low, the first row that matches wins (yellow, then blue, then red). The mood colours breathe slowly and fade into each other. The LED also joins in with what is happening: orange while eating, pink while being petted, dim purple while napping, flashing red while angry, teal while you focus, blue when it's time to drink, and a rainbow while playing, tumbling or levelling up.

### Stats screen

Tap **Button 2** to see Starbie's JOY, ENERGY and FULL bars with their numbers, plus the room temperature (°C) and humidity (%) from the DHT11. If the DHT11 has not produced a reading yet, the screen shows `--`. The temperature and humidity are display-only; they do not affect the pet or the LED.

## Help

- **Display blank?** Check the modules are soldered, not just sitting on pin headers.
- **Black screen after installing, and the PC keeps connecting and disconnecting?** Unplug it, hold the **B** button on the XIAO while plugging it back in, and install again.
- **Upload fails because the port is busy?** Close the Arduino Serial Monitor and any other Starbie tabs.
- **Code too big to upload?** Set **Tools > Partition Scheme** to **No OTA (2MB APP/2MB SPIFFS)** and use version 4 or newer of the ESP32 boards package.
- **Ball moves the wrong way in the menu?** Change `SWAP_MPU_AXES`, `MENU_X_DIRECTION` or `MENU_Y_DIRECTION` at the top of `Starbie.ino`.
- **Picture upside down?** Change `SCREEN_ROTATION`.
- **No Wi-Fi or Bluetooth?** Make sure the antenna is clipped on.
- **Temperature shows `--`?** The DHT11 hasn't produced a reading yet.

## Tech Stack

- **KiCad** - schematic and PCB design
- **Robu** - PCB fabrication quote and preview
- **Arduino (C++)** - the firmware
- **Seeed XIAO ESP32-C3** - the brain
- **Adafruit GFX / SSD1306 + DHT sensor library** - display and sensor drivers
- **Preferences (ESP32)** - saving the pet's stats to flash
- **Web Bluetooth and Web Serial** - the remote page talking to Starbie
- **HiveMQ** - the free public message server for online play
- **Open-Meteo** - weather data
- **esptool-js** - the browser installer

## Project Structure

```
Starbie/
├── Starbie.ino          # the whole firmware, one file
├── partitions.csv       # flash layout, two app slots for updates over Wi-Fi
├── pcb/                 # KiCad project, schematic and PCB
│   ├── Starbie.kicad_pro
│   ├── Starbie.kicad_sch
│   └── Starbie.kicad_pcb
├── output files/
│   └── Starbie.zip      # gerbers and drill files
├── BOM.csv              # bill of materials
├── docs/                # the website: phone remote and installer
│   ├── index.html       # the remote and visitor page
│   └── install/         # browser installer and the ready-made firmware
├── tools/installer/     # source of the browser installer
├── assets/              # README and journal images
├── journal.md           # build journal
└── LICENSE
```

## Build Journal

Every design and build session, with timelapses and photos, is in [journal.md](journal.md).

## What I Learned

- Importing custom symbols and footprints into KiCad, and assigning footprints to symbols
- Getting the schematic into the PCB editor (through the project manager) and fixing DRC errors like overlapping edge cuts
- Using vias to route on both layers instead of cramming everything onto the front copper
- Sourcing a BOM across multiple suppliers when no single shop has everything
- Swapping a part for one that's actually on the market and updating the PCB to match

## License

This project is licensed under the [MIT License](LICENSE). You're free to use, modify, and share it, as long as the original copyright notice is kept.
