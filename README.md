<div align="center">

# Starbie

**A tiny motion-controlled digital pet, basically a desktop Tamagotchi. Totally not a Starboy.**

A star-shaped PCB pet you tilt, shake and feed, with an OLED face, a mood LED and two clicky switches.

![Hackatime](https://hackatime.hackclub.com/api/v1/badge/U0B4TE3MN1G/Senvor/Starbie)

**[Play with mine](https://starbie.senvor.dev/?pet=f1c981a7)** · **[Remote](https://starbie.senvor.dev/)** · **[Install](https://starbie.senvor.dev/install/)** · **[About](https://senvor.dev/projects/starbie/)**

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
- **Two mechanical switches** (Gateron Milky Pro Yellow with Cherry-style keycaps) for input
- **Stats saved to flash**, so your pet remembers you after a reset

## Why I Built It

I made Starbie for [HalfLife](https://halflife.hackclub.com), following their Week 1 PCB design tutorial.

Since this is my second hardware project, I wanted to build something a bit more interesting than my first one. Starbie is a tiny motion-controlled digital pet, basically a desktop Tamagotchi (totally not a Starboy).

And yeah, I'm also trying to get that 3D printer prize lol. HalfLife gives me a reason to actually design, build and document my projects instead of leaving them as ideas.

## The Schematic

The schematic was made in KiCad and shows how all the components are connected to the XIAO ESP32-C3.

<div align="center">
<img src="assets/schematic.png" alt="Schematic" width="700">
</div>

## The PCB Design

I designed the board using KiCad, with a custom shape and footprints for the components.

<div align="center">
  <img src="assets/PCB.png" alt="Starbie PCB layout in KiCad" width="700" />
</div>

## Fabrication

Here's the final manufacturing quote and preview from Robu before it becomes reality:

<div align="center">
    <img src="assets/Robu.png" alt="Robu" width="800"/>
</div>

## Firmware

The firmware is written for the XIAO ESP32-C3 and handles Starbie's sensors, display, RGB LED and buttons. It reads movement data from the MPU6050 and temperature and humidity from the DHT11, with the OLED used to display information.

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

### Controls

Starbie has two buttons. Each one does something different when you tap it and when you hold it.

| Where you are | Tap Button 1 (SW1) | Hold Button 1 | Tap Button 2 (SW2) | Hold Button 2 |
|---|---|---|---|---|
| Pet | Open the menu | Play Star Catch | Stats | Settings |
| Menu | Confirm the choice | Teach a move for the choice | Stats | Settings |
| Stats and top visitors | Open the menu | - | Next page | Settings |
| Level | Try on the next hat | - | Next page | Settings |
| Alarm or timer ringing | Stop it | - | Stop it | - |
| Star Catch | Play again (after game over) | - | Back to the pet | - |
| Settings | Change the value | - | Next setting | Back to the pet |

- **Both buttons together** turn the screen off. You then have 3 seconds to put it down. After that, press any button or pick Starbie up to wake it.
- **Shake** Starbie on the pet screen to play with it.

Both buttons are debounced in software (30 ms), and a hold is 0.7 seconds.

### Star Catch

Hold **Button 1** to start. Tilt Starbie to slide the basket and catch the falling stars. They get faster with every catch, and three misses end the round. Finishing a round gives joy and XP but costs 5 energy, and your best score is saved.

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
| PHONE | OFF, ON | Bluetooth, for the phone remote |
| ONLINE | OFF, ON | Lets anyone with your link play with Starbie over the internet |

### Phone remote, clock and weather

[starbie.senvor.dev](https://starbie.senvor.dev) is a remote for Starbie. The page is in the `docs` folder and needs no server or account. You can also [install the ready-made code](https://starbie.senvor.dev/install/) from Chrome or Edge on a computer, without the Arduino IDE.

- **On an Android phone**, open it in Chrome and connect by Bluetooth. You can feed, pet, play, shake and make Starbie say something.
- **On a computer**, open it in Chrome or Edge and connect by USB. Close the Arduino Serial Monitor first, since only one program can use the port.
- **The real screen:** once connected by USB or Bluetooth, the page shows what is really on Starbie's screen, live. Online visitors see an animated Starbie instead, unless you tick "Let them see its real screen". That makes your clock, weather and messages public too.
- **Its buttons and settings:** press the real Button 1 and Button 2 from the page, and change the brightness, sleep time, mood light and needs.
- **Clock and weather:** connect by USB or Bluetooth, then enter your Wi-Fi name, password and city. The password is saved on the board only and is never in this repo. Over Bluetooth, the firmware only takes it from a phone or computer that was paired with the 6-digit code on Starbie's screen, so it's always encrypted. The home screen then shows the time and the weather, and when it rains or snows outside, it does on the screen too.

- **Let anyone play:** with Wi-Fi set up, tick "Let anyone online play with my Starbie" on the page and share the link it shows. The link opens a separate, simpler page for playing. Visitors can feed, play, pet, nap, shake and write up to 20 letters on its screen, one thing every few seconds. A simple filter stops the worst words, links and phone numbers, but it can't catch everything. They also see how many people are there, each other's reactions, and Starbie's diary: the last 100 things that visitors did. They can't change settings, or see your Wi-Fi.
- **Top visitors:** visitors can play Star Catch on their page. The best 5 scores are saved on Starbie and shown on its own screen, after the level page. The game runs in the visitor's browser, so somebody who knows how could send a fake score. You can clear the list on the remote page.
- **Updates over Wi-Fi:** when there's a new version, the remote page shows an **Update now** button. Starbie downloads it from starbie.senvor.dev over a secure connection, checks it, and restarts. Everything it learned stays. If a new version crashes right after it starts, the old one comes back.

Online play goes through a free public message server (HiveMQ), so treat everything Starbie sends there as public: its stats, its mood and whether it's switched on. It's off until you turn it on. Playing over Bluetooth needs no code, so anyone nearby could feed your pet. Changing Wi-Fi or online play and pressing its buttons does need the code. Turn PHONE off if you don't want that. Weather data comes from [Open-Meteo](https://open-meteo.com/). The XIAO needs its small clip-on antenna for all of this.

### Tilt menu

1. Press **Button 1** to open the menu. The way you are holding Starbie at that moment becomes the centre.
2. Tilt Starbie. The MPU6050 accelerometer moves a ball around the screen. The screen is split into four sectors by two diagonal lines: **NAP** (top), **PLAY** (right), **FEED** (bottom) and **PET** (left).
3. The sector in the direction you tilt is highlighted. A small dead zone in the middle means nothing is highlighted until you tilt past it.
4. Press **Button 1** again to confirm. If nothing is highlighted, nothing happens and the menu stays open.
5. Tapping **Button 2** while the menu is open leaves the menu without choosing anything and shows the stats screen instead.

Which physical tilt direction moves the ball to which sector depends on how the MPU6050 is mounted. If the ball moves the wrong way, change `SWAP_MPU_AXES`, `MENU_X_DIRECTION` or `MENU_Y_DIRECTION` at the top of `Starbie.ino`. If the picture is upside down, change `SCREEN_ROTATION`.

Each action changes the pet's three stats (each stays between 0 and 100):

| Action | Joy | Energy | Fullness | What you see |
|---|---|---|---|---|
| NAP | +1 | +18 | −4 | A yawn, then 48 seconds asleep under a blanket, with floating Zs and a moon |
| PLAY | +12 | −9 | −5 | Starbie chases a bouncing ball, jumps over it and bounces it on its head |
| FEED | +3 | +2 | +18 | A cookie drops in and Starbie eats it bite by bite, then hops happily |
| PET | +7 | 0 | 0 | A hand strokes Starbie's head while hearts float up |

**Tilt:** the home screen has real physics. Tilt Starbie far enough and it slides off its feet and rolls to whichever side is down, then stands up again when you hold it level. A toy ball lies around too: it rolls with the tilt, bounces off the walls and off Starbie, and gets kicked when Starbie walks into it.

**Shake:** on the pet screen, shaking Starbie gives +5 joy, −2 energy and −1 fullness, wakes a sleeping pet, and has a 0.65 second cooldown. Starbie also goes flying: it falls towards whichever side is really down, bounces off the walls, spins when it rubs along them, counts its bonks, and ends up dizzy. Ten bonks in one go make it angry: it stomps around with steam coming out for 15 seconds, or until you pick any menu action to calm it down. The `PHYSICS_` settings at the top of `Starbie.ino` change how wild it is. Shaking does nothing while the menu or stats screen is open.

Stats are saved to flash after every action and every shake, so Starbie remembers them after a reset. Stats only drain over time if you turn NEEDS on in the settings.

### Status LED

The RGB LED shows Starbie's mood. The firmware checks the stats in this order and shows the first one that matches:

| Colour | Condition | Meaning |
|---|---|---|
| Yellow | Fullness is 25 or below | Hungry |
| Blue | Energy is 25 or below | Tired |
| Red | Joy is 25 or below | Needs play |
| Green | None of the above (all three stats are above 25) | Happy |

If more than one stat is low, the first row that matches wins (yellow, then blue, then red). The mood colours breathe slowly and fade into each other. The LED also joins in with what is happening: orange while eating, pink while being petted, dim purple while napping, flashing red while angry, and a rainbow while playing, tumbling or levelling up.

### Stats screen

Tap **Button 2** to see Starbie's JOY, ENERGY and FULL bars with their numbers, plus the room temperature (°C) and humidity (%) from the DHT11. If the DHT11 has not produced a reading yet, the screen shows `--`. The temperature and humidity are display-only; they do not affect the pet or the LED.

## Getting Started

The firmware is one file, `Starbie.ino`.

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

## Bill Of Materials

Also in [BOM.csv](BOM.csv). Grouped by supplier. Subtotals exclude shipping. StacksKB prices are what was actually charged (₹ converted at the payment rate, 1 INR = $0.01167).

| Item | Qty | Supplier | Cost/item | Total Cost | Link |
|---|---:|---|---:|---:|---|
| XIAO ESP32-C3 | 1 | hubtronics | $7.17 | $7.17 | https://hubtronics.in/seeed-studio-xiao-esp32c3 |
| MPU-6050 GY-521 | 1 | hubtronics | $2.00 | $2.00 | https://hubtronics.in/gy-521-mpu-6050-gyro-accelerometer-module |
| 5mm RGB LED, 4-leg (pack of 5) | 1 | hubtronics | $0.32 | $0.32 | https://hubtronics.in/5mm-rgb-led-4-legs |
| 0.96-inch I2C OLED, white | 1 | hubtronics | $1.78 | $1.78 | https://hubtronics.in/0.96inch-i2c-4pin-oled-module-white |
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

## Tech Stack

- **KiCad** - schematic and PCB design
- **Robu** - PCB fabrication quote and preview
- **Arduino (C++)** - the firmware
- **Seeed XIAO ESP32-C3** - the brain
- **Adafruit GFX / SSD1306 + DHT sensor library** - display and sensor drivers
- **Preferences (ESP32)** - saving the pet's stats to flash

## Project Structure

```
Starbie/
├── Starbie.ino       # the whole firmware, one file
├── docs/             # the website: phone remote and installer
├── tools/            # source of the browser installer
├── pcb/              # KiCad project, schematic and PCB
├── output files/     # fabrication outputs (Starbie.zip)
├── assets/           # README images
├── BOM.csv           # bill of materials
├── journal.md        # build journal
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
