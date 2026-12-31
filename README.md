<div align="center">

# Starbie

**A tiny motion-controlled digital pet, basically a desktop Tamagotchi. Totally not a Starboy.**

A star-shaped PCB pet you tilt, shake and feed, with an OLED face, a mood LED and two clicky switches.

![Hackatime](https://hackatime.hackclub.com/api/v1/badge/U0B4TE3MN1G/Senvor/Starbie)

**[Play with mine](https://starbie.senvor.dev/?pet=f1c981a7)** · **[Remote](https://starbie.senvor.dev/)** · **[Install](https://starbie.senvor.dev/install/)** · **[About](https://senvor.dev/projects/starbie/)** · **[Build journal](journal.md)**

<!-- PHOTO: finished Starbie, front (hero photo) -->
[![Starbie demo video](https://img.youtube.com/vi/g9UE37HzDQk/maxresdefault.jpg)](https://youtu.be/g9UE37HzDQk)

[Watch the demo on YouTube](https://youtu.be/g9UE37HzDQk)

<img src="assets/render.png" alt="Starbie 3D render with all parts mounted" width="800" />

</div>

---

## What is it?

Starbie is a small digital pet built around the XIAO ESP32-C3. It lives on its own star-shaped PCB:

- **MPU6050** for movement, so you steer the menu by tilting and play by shaking
- **DHT11** for the room's temperature and humidity (not fitted yet, see below)
- **0.96" OLED** for the pet, the menus and the stats
- **RGB LED** that shows the pet's mood
- **Two mechanical switches** (Gateron Milky Yellow Pro with Cherry-style keycaps) for input
- **Stats saved to flash**, so your pet remembers you after a reset

It's my build project for [Hack Club Forge](https://forge.hackclub.com/projects/5444). Everything you need to make your own is in this repo: the KiCad files, the gerbers, the BOM and the firmware.

## Why I Built It

I made Starbie for [HalfLife](https://halflife.hackclub.com), following their Week 1 PCB design tutorial.

It's my second hardware project, so I wanted to build something more interesting than my first one. Starbie is a tiny motion-controlled digital pet, basically a desktop Tamagotchi (totally not a Starboy).

And yeah, I was also trying to get that 3D printer prize lol. HalfLife gave me a reason to actually design, build and document my projects instead of leaving them as ideas.

In the end I submitted it to [Forge](https://forge.hackclub.com) instead, because I liked it more.

## Features

- **Tilt menu**: tilt to pick NAP, PLAY, FEED or PET, then press Button 1.
- **Real physics**: it rolls when you tilt it, bonks the walls when you shake it, and gets angry if you overdo it.
- **Focus mode and water reminders**: it studies with you, and reminds you to drink.
- **Moods and dreams**: it remembers how you treated it yesterday, and dreams while it naps.
- **Star Catch**: a tilt game where you catch falling stars, with your best score saved.
- **Levels and hats**: XP from playing, a baby and grown-up look, and six hats to unlock.
- **Teach it your moves**: a tiny neural network on the ESP32-C3 learns a move you make up and links it to an action.
- **Overfeed it and it explodes**: 4 foods, a ghost, sickness, poop, and random visits from a UFO.
- **8 badges** to find.
- **Nights and special days**: moon and stars at night, fireworks on special days and your birthday.
- **Phone remote**: a web page that talks to Starbie over Bluetooth or USB, with its real screen live, clock, weather, alarm and timer.
- **Online play**: share a link and anyone can feed and play with your Starbie, with a visitor diary and top scores.
- **Updates over Wi-Fi**, and a browser installer so you don't need the Arduino IDE.

<div align="center">
  <img src="assets/day3-visitor-page.webp" alt="The visitor page, live with the real Starbie" width="600" />
  <br/>
  <i>The visitor page, live with the real Starbie.</i>
</div>

## Hardware

### Schematic

Made in KiCad. It shows how every part connects to the XIAO ESP32-C3.

<div align="center">
<img src="assets/schematic.png" alt="Schematic" width="700">
</div>

### PCB

I designed the board in KiCad, with a custom star shape and footprints for the parts.

<div align="center">
  <img src="assets/PCB.png" alt="Starbie PCB layout in KiCad" width="700" />
</div>

### Wiring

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

The RGB LED is common anode (tied to 3.3V), so the firmware uses inverted PWM: 0 is fully on and 255 is off. The OLED is expected at I2C address `0x3C` and the MPU6050 at `0x68` or `0x69`. The firmware reads the MPU6050 directly, so boards with a compatible clone chip work too.

### Fabrication

The board was made through Robu's online PCB service. This is the quote and preview:

<div align="center">
    <img src="assets/Robu.png" alt="Robu PCB quote and preview" width="800"/>
</div>

`output files/Starbie.zip` has the copper, mask, paste and silkscreen layers for both sides, the edge cuts, the job file and the plated and non-plated drill files.

## Bill of Materials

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

## How to Build It

### 1. Order the PCB

Upload [output files/Starbie.zip](output%20files/Starbie.zip) to a PCB maker. I used Robu's online PCB service (it's in the BOM).

### 2. Get the parts

Everything is in the [Bill of Materials](#bill-of-materials). No single shop had it all, so I bought from Hubtronics, Robu and StacksKB. The XIAO also needs its small clip-on antenna for Wi-Fi and Bluetooth.

### 3. Solder it

1. Solder the MPU6050, the OLED and the XIAO to the board. Don't just push them onto pin headers and hope: loose pins barely touch the holes and the display stays blank.
2. Heat the pin and the ring together, then feed the solder in. Don't melt it on the iron, and don't sit right above the smoke.
3. Solder the two switches and put the keycaps on.
4. Solder the RGB LED with the 330Ω resistors, and the DHT11 with the 10kΩ resistor. The [schematic](assets/schematic.png) shows which goes where.
5. Clip the antenna onto the XIAO.

### 4. Flash the firmware

**The easy way:** open [starbie.senvor.dev/install](https://starbie.senvor.dev/install/) in Chrome or Edge on a computer, plug Starbie in by USB and follow the steps. If it can't connect, unplug it, hold the tiny **B** button on the XIAO, plug it back in while holding B, count to 3, then let go. The install carries on by itself.

**With the Arduino IDE:** the firmware is one file, `Starbie.ino`.

1. Install ESP32 board support (version 4 or newer) and pick the **Seeed XIAO ESP32-C3** board.
2. Set **Tools > USB CDC On Boot** to **Enabled**, since the green and blue LED pins (D6, D7) are also the serial pins.
3. Set **Tools > Partition Scheme** to **No OTA (2MB APP/2MB SPIFFS)**, because the code is too big for the default. The real layout comes from `partitions.csv` next to the code: two 1.9 MB slots, so Starbie can update itself over Wi-Fi.
4. Install **Adafruit GFX Library**, **Adafruit SSD1306** and **DHT sensor library** from the Library Manager (click **Install All** for dependencies).
5. Change anything you like in the **BEGINNER SETTINGS** section at the top (pins, starting stats, tilt directions, the pet sprite), then upload.

Want a fresh pet? Set `RESET_SAVED_PET_ON_BOOT` to `true`, upload once, then set it back to `false`.

### 5. Connect the remote

Open [starbie.senvor.dev](https://starbie.senvor.dev) and connect by USB or Bluetooth. From there you can set up Wi-Fi, the clock, weather and online play.

## Build

Photos from the build so far. The full story, with timelapses, is in the [build journal](journal.md).

<div align="center">
  <img src="assets/cutout/pcb-arrived.webp" alt="Starbie PCB with the XIAO ESP32-C3, MPU-6050 and LED fitted on pin headers" width="500" />
  <br/>
  <i>The PCBs arrived.</i>
  <br/><br/>
  <img src="assets/cutout/soldered-oled.webp" alt="Soldered OLED" width="500" />
  <br/>
  <i>The OLED, after a whole fight with a blocked hole.</i>
  <br/><br/>
  <img src="assets/cutout/day2-back.webp" alt="The back of the Starbie PCB" width="500" />
  <br/>
  <i>The back. Not the prettiest, but it works.</i>
</div>

<div align="center">
  <img src="assets/cutout/finished-front.webp" alt="The finished Starbie board from the front, switched on" width="500" />
  <br/>
  <i>Finished, from the front.</i>
  <br/><br/>
  <img src="assets/cutout/finished-back.webp" alt="The back of the finished Starbie board" width="500" />
  <br/>
  <i>And the back.</i>
</div>

> **Submitting without the DHT11.** So my parcel with the DHT11 and the 330 ohm resistors got marked as "delivered" by the courier. It never got delivered. And this is the second time it happened, the first order went the exact same way. Nobody called, nobody showed up, they just marked it and left. Sorting this out will take at least another week, and Forge closes on January 1st, so I'm not waiting anymore. The LED runs on 10k resistors for now (the 330s would be bright af anyway), and the stats page just shows `--` for temperature and humidity. As soon as the parcel actually shows up, I'll solder the DHT11 and the 330s.

<!-- PHOTO: finished Starbie in hand, showing the mood LED -->

## How to Use It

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

- Pages close by themselves after 12 seconds, so Starbie always comes back.
- **Both buttons together** turn the screen off. Once it has been lying still for 3 seconds, picking it up wakes it, and so does any button.
- Buttons are debounced in software (30 ms), and a hold is 0.7 seconds.

### Tilt menu

1. Press **Button 1**. The way you're holding Starbie right then becomes the centre.
2. Tilt it. A ball moves around the screen, which is split into four sectors: **NAP** (top), **PLAY** (right), **FEED** (bottom) and **PET** (left). There's a small dead zone in the middle.
3. Press **Button 1** again to pick the highlighted one. **Button 2** leaves without picking.

**FEED** opens a second menu: **COOKIE** (top), **CAKE** (right), **APPLE** (bottom) and **CHILLI** (left). While Starbie is sick, **MEDS** takes the cake's place, and while there's poop on the floor, PET turns into **CLEAN**.

Holding **Button 1** opens the fun menu instead: **FOCUS** (top), **STARS** (right), **BADGES** (bottom) and **TOP 5** (left), the best visitors at Star Catch.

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

If the ball moves the wrong way, change `SWAP_MPU_AXES`, `MENU_X_DIRECTION` or `MENU_Y_DIRECTION` at the top of `Starbie.ino`. If the picture is upside down, change `SCREEN_ROTATION`.

### Tilt and shake

**Tilt** it about 20 degrees and Starbie slides off its feet and rolls to whichever side is down, then stands up when you hold it level. A toy ball rolls around too, bouncing off the walls and off Starbie.

**Shake** it on the pet screen for +5 joy, −2 energy and −1 fullness, with a 0.65 second cooldown. A napping Starbie needs a real shake to and fro to wake up, so you can put it down in peace. Starbie goes flying, bounces off the walls, counts its bonks and ends up dizzy. The `PHYSICS_` settings at the top of `Starbie.ino` change how wild it gets.

Stats are saved to flash after every action and shake. They only drain over time if you turn NEEDS on in the settings.

### Star Catch and levels

Hold **Button 1**, tilt right to **STARS** and press Button 1. Tilt to slide the basket and catch the falling stars. They get faster with every catch, and three misses end the round. A round gives joy and XP, costs 5 energy, and your best score is saved.

Every menu action gives 2 XP and every star gives 1 XP. Each level takes 25 XP. Starbie is a baby until level 5, and from level 10 it's a grown-up with a scarf. Hats unlock at levels 3 (bow), 5 (cap), 7 (party hat), 10 (crown), 15 (halo) and 20 (wizard hat). Tap Button 1 on the level page to try them on, or pick one on the remote page.

### Teach it your moves

1. Open the menu, tilt to an action and **hold Button 1** (or start from the [remote page](https://starbie.senvor.dev)).
2. Hold still for a moment, then do your move. Do it 5 times, stopping after each one.
3. Wait a few seconds while it learns. From then on, that move on the pet screen does that action.

Each action can have one move of up to 2 seconds. The sensor's acceleration and turning become 73 numbers, which go through 16 neurons to 5 answers: one per action, plus "none of these". Your 5 examples are varied a little to make more, and made-up wrong moves teach it what to ignore. The examples are saved on the board, and it learns from them again every time it's switched on.

### Focus, water, alarm and timer

- **Focus:** hold Button 1 and tilt up, or pick your own time on the remote page. Starbie puts its glasses on and reads for 25 minutes while you study. Pick it up and it gets mad. You get 10 XP at the end, and 5 more if you left it alone. Visitors can't disturb you.
- **Water:** every hour between 8:00 and 22:00, it asks you to drink something. Press any button once you have. Change how often, or turn it off, on the remote page.
- **Alarm and timer:** set them on the remote page. Starbie jumps and the screen flashes for up to 3 minutes, until you press a button or shake it. There's no speaker, so no sound. The alarm needs Wi-Fi for the time. The timer doesn't, but it's forgotten if the power goes out.

### Moods, dreams and nights

**It gets angry** when you bonk it 6 times in one go, shake it 3 times in 25 seconds, hold it upside down, wake it from a nap, pet or play with it 6 times in 30 seconds, or let it starve, get very bored or leave 3 poops on the floor. It stomps around with steam coming out for 20 seconds and won't play or nap. Pet it or feed it to be forgiven.

**It remembers how you treat it.** Be nice all day and it's cheerful the whole next day. Be mean and it wakes up grumpy until you do 5 nice things. This needs the clock.

**It dreams** while it naps, about cookies, flying, you, aliens, being a fish, or a nightmare, and tells you when it wakes up.

**Nights and special days:** once it knows the time, the moon and stars come out from 22:00 to 6:00, it walks slower and yawns, and the LED dims. On New Year, Holi, Diwali, your birthday (set on the remote page) and the other days in `SPECIAL_DAYS` there are fireworks.

### What can go wrong

- **It explodes.** Feed it when it's already 100% full and it grows with every bite. The third meal is one too many: it swells up and explodes, loses a whole level, and floats around as a ghost for a minute. Online visitors can't make this happen.
- **It gets sick** from 5 cookies or cakes without an apple in between. It loses joy and energy and won't play until you give it MEDS.
- **It poops** a while after a meal, and gets sadder until you clean up.

Nice things happen too: a UFO borrows it, a butterfly comes by, or a gift lands. There are also 8 badges to find (hold Button 1 and tilt down). All the numbers are at the top of `Starbie.ino`.

### Settings

| Setting | Choices | What it does |
|---|---|---|
| BRIGHT | LOW, MID, MAX | Screen brightness |
| SLEEP | OFF, 1 MIN, 5 MIN | Turns the screen off when nothing happens |
| NEEDS | OFF, ON | When ON, every stat drops by 1 every 5 minutes, so Starbie needs looking after |
| LIGHT | OFF, ON | The mood LED |
| BLUETOOTH | OFF, ON | Lets a phone or computer connect without a cable |
| ONLINE | OFF, ON | Lets anyone with your link play with Starbie over the internet |

### Mood LED

Only one colour is on at a time. The firmware checks the stats in this order and shows the first one that matches:

| Colour | Condition | Meaning |
|---|---|---|
| Dim green | It's sick | Needs medicine |
| Blinking red | Fullness is 25 or below | Hungry |
| Blue | Energy is 25 or below | Tired |
| Red | Joy is 25 or below | Needs play |
| Dim red | It's a grumpy day | Grumpy |
| Green, blue and red, taking turns | None of the above | Happy |

The LED also joins in: red while eating or being petted, dim blue while napping, flashing red while angry, green while you focus, blue when it's time to drink, and all three quickly in turn while playing, tumbling or levelling up.

**When Starbie starts, it shows red, green and blue one after the other.** If one stays dark, check the solder joint and resistor of that leg. **Test colours** in the remote page's settings does the same. Green shines much brighter than the other two, so it only gets 25% power, and you can change that there too.

### Stats screen

Tap **Button 2** to see the JOY, ENERGY and FULL bars, plus the room temperature (°C) and humidity (%) from the DHT11. It shows `--` until the DHT11 has a reading. Temperature and humidity are display only; they don't affect the pet.

## Phone Remote and Online Play

[starbie.senvor.dev](https://starbie.senvor.dev) is a remote for Starbie. It lives in the `docs` folder and needs no server or account.

- **Connect:** on an Android phone, use Chrome and Bluetooth. On a computer, use Chrome or Edge and USB (close the Arduino Serial Monitor first).
- **Its real screen, live:** once connected, the page shows what's really on Starbie's screen, and works like a touchscreen. Tap Starbie to pet it, hold for the menu, swipe to throw it, kick the ball, clean the poop, or drag your finger for Star Catch. You can also press its buttons and change its settings from the page.
- **Clock and weather:** enter your Wi-Fi name, password and city. The password is saved on the board only and is never in this repo. Over Bluetooth, Starbie only takes it from a device paired with the 6-digit code on its screen, so it's always encrypted. The home screen then shows the time and weather, and when it rains or snows outside, it does on the screen too.
- **Let anyone play:** with Wi-Fi set up, tick "Let anyone online play with my Starbie" and share the link. Visitors get a simpler page where they can feed, play, pet, nap, shake and write up to 20 letters on its screen, one thing every few seconds. A simple filter stops the worst words, links and phone numbers, but it can't catch everything. They see how many people are there, each other's reactions and Starbie's diary: the last 100 things visitors did. They can't change settings or see your Wi-Fi. They see an animated Starbie unless you tick "Let them see its real screen", which makes your clock, weather and messages public too.
- **Top visitors:** visitors can play Star Catch too, and the best 5 scores show on Starbie's own screen. The game runs in their browser, so someone who knows how could send a fake score. You can clear the list on the remote page.
- **Updates over Wi-Fi:** when there's a new version, the page shows **Update now**. Starbie downloads it from starbie.senvor.dev over a secure connection, checks it and restarts, keeping everything it learned. If the new version crashes right after it starts, the old one comes back.

Online play goes through a free public message server (HiveMQ), so treat what Starbie sends there as public: its stats, its mood and whether it's on. It's off until you turn it on. Playing over Bluetooth needs no code, so anyone nearby could feed your pet, but changing Wi-Fi, online play or pressing its buttons does need the code. Turn BLUETOOTH off if you don't want that. Weather comes from [Open-Meteo](https://open-meteo.com/).

## Help

- **Display blank?** Check the modules are soldered, not just sitting on pin headers.
- **Black screen after installing, and the PC keeps connecting and disconnecting?** Unplug it, hold **B** on the XIAO while plugging it back in, and install again.
- **Port busy?** Close the Arduino Serial Monitor and any other Starbie tabs.
- **Code too big to upload?** Set **Partition Scheme** to **No OTA (2MB APP/2MB SPIFFS)** and use version 4 or newer of the ESP32 boards package.
- **Ball moves the wrong way, or picture upside down?** See the settings named in [Tilt menu](#tilt-menu).
- **No Wi-Fi or Bluetooth?** Make sure the antenna is clipped on.
- **Temperature shows `--`?** The DHT11 hasn't produced a reading yet.

## Tech Stack

- **KiCad** - schematic and PCB design
- **Robu** - PCB fabrication
- **Arduino (C++)** - the firmware, on a **Seeed XIAO ESP32-C3**
- **Adafruit GFX / SSD1306 + DHT sensor library** - display and sensor drivers
- **Preferences (ESP32)** - saving the pet to flash
- **Web Bluetooth and Web Serial** - the remote page talking to Starbie
- **HiveMQ** - the free public message server for online play
- **Open-Meteo** - weather data
- **esptool-js** - the browser installer

## Project Structure

```
Starbie/
├── Starbie.ino          # the whole firmware, one file
├── partitions.csv       # flash layout, two app slots for updates over Wi-Fi
├── pcb/                 # KiCad project (open Starbie.kicad_pro), schematic and PCB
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

## What I Learned

- Importing custom symbols and footprints into KiCad, and assigning footprints to symbols
- Getting the schematic into the PCB editor (through the project manager) and fixing DRC errors like overlapping edge cuts
- Using vias to route on both layers instead of cramming everything onto the front copper
- Sourcing a BOM across multiple suppliers when no single shop has everything
- Swapping a part for one that's actually on the market and updating the PCB to match

## License

This project is licensed under the [MIT License](LICENSE). You're free to use, modify, and share it, as long as the original copyright notice is kept.
