# Remote Buzzer

A small box with a speaker that sounds when one of your sensors has news: somebody presses the call button, water leaks, a door stays open. It listens to the sensors' own radio reports, so it needs no Wi-Fi and no internet. You can print and build it yourself. It runs from a USB phone charger, and a battery takes over in a power cut.

| Closed | Battery pack tipped out |
|---|---|
| ![The closed buzzer: a round speaker grille, a red button marked QUIET, a green light, and a turning bar over the battery pack](docs/images/closed.png) | ![The battery pack tipped out of the case](docs/images/pack_out.png) |

The case is 83 × 105 × 24 mm, and 32 mm at the speaker. A turning bar holds the battery pack in. The charger's cable, which leaves the top, is not drawn.

![Top and bottom of the circuit board](docs/images/pcb.png)

![The board with the radio boards on it](docs/images/pcb_assembled.png)

> [!NOTE]
> This is an open-source prototype, shared for you to build, learn from and improve. The programs are tested on a computer, and trying them on real boards is the next step. Please review the design for your own needs and use it at your own discretion. If you build one, we'd love to hear how it goes.

> [!IMPORTANT]
> **It is a convenience, not an alarm system.** Radio reports get lost, and a report that the buzzer does not hear makes no sound. It must not replace a certified smoke, gas or carbon monoxide alarm, a nurse call or an emergency button.

## What it does

- **Sounds for the sensors you choose,** with a siren, a ding-dong or a short chime, so that you can tell a leak from a visitor.
- **Works out of the box.** Everything that the receiver warns about already has a sound. You only change what you don't like.
- **Has one button.** A press makes it quiet. When nothing sounds, a press tests the speaker and the radio.
- **Notices a bad place.** If it misses three reports of a sensor in a row that the receiver did get, it gives two low beeps.
- **Notices a dead sensor.** If a leak, gas, smoke, CO, fall or flood sensor or a call button is not heard any more, it gives three falling notes. You can turn this on for every other sensor too.
- **Goes on in a power cut,** for about three days by calculation.
- **Shows up on the [LoRa Receiver](https://github.com/boodskap/lora-receiver)'s web page,** which can pass its state on to [Boodskap](https://boodskap.io), an IoT platform. From the web page you can make it ring, or keep it quiet at night.
- **Works with a LoRaWAN gateway** instead: your network server tells it when to ring.

You can use as many buzzers as you like. They only listen, so they do not disturb each other or the sensors.

## Which sensor makes which sound

| Sound | When a sensor says yes to |
|---|---|
| **Siren**, until you press the button. It comes back for five seconds every ten minutes while the sensor still says yes | `leak`, `gas_leak`, `smoke`, `co_alarm`, `fallen`, `water_high` |
| **Ring**, ding-dong every 15 seconds for five minutes, or until you press the button | `called`, `alarm`, `running_dry`, `left_on`, `left_open`, `missed`, `disturbed` |
| **Chime**, once | everything else that the receiver warns about, such as `arrived`, `finished`, `full` or `refill` |
| Nothing | plain states, such as `open` or `motion`, until you choose a sound for them |

After five minutes the siren sounds for ten seconds in every minute.

### A sensor that went silent

Sensors report regularly even when there is no news. When three of these reports in a row are missing, the sensor may have an empty battery or be broken. The receiver's web page goes by the same rule.

- For sensors that people count on (leak, gas leak, smoke, CO, fall, flood and the call button) you hear **three falling notes** every 15 seconds for five minutes, and then once an hour until you press the button or the sensor is back. Meanwhile the light flashes.
- Other sensors make no sound. Choose one with `sound 4A2F silent chime`, or for all of them with `sound all silent chime`.
- **It takes as long as three reports,** for example nine hours for a leak sensor with its first settings. A shorter `period_s` on the sensor's card on the receiver's page brings the warning sooner and costs battery.
- A sensor tells its period after a restart, or when its settings change. Until then the buzzer goes by the first setting of the leak sensor (3 hours) and one hour for the others that people count on. If you had chosen a longer one, there can be one false warning, and then it knows. For all other sensors it waits a day and a half.
- It remembers the sensors when it is switched off. If you no longer use one, type `forget 4A2F` over USB, or it goes on missing it.
- The setting for quiet nights keeps these notes quiet too.
- Sensors that the receiver sent to a LoRaWAN gateway are left out. If you switched one over USB, use `forget`.

### Choosing without a computer

Something chimed or rang that you never want to hear again? Hold the button for five seconds, within ten minutes. Three falling beeps mean that this reading of this sensor stays silent from now on. One low beep means no: a siren can only be silenced for good over USB.

### Choosing over USB

Connect the XIAO to a computer with a USB data cable. Open the Arduino IDE's Serial Monitor with line ending "New Line", and type:

| Type | What it does |
|---|---|
| `heard` | Lists the sensors that were heard, with their readings, sounds and signal |
| `sound 4A2F open chime` | Chimes when the door sensor 4A2F opens. The receiver's web page shows the same four characters in a new sensor's name |
| `sound all arrived none` | No sound for `arrived`, whichever sensor it is |
| `sound 4A2F silent chime` | A chime when this sensor is not heard any more. Also `ring` for the three notes with reminders, or `none` |
| `forget 4A2F` | Forgets a sensor that you no longer use |
| `sound all all none` | Silence for everything that is not chosen by itself. Start with this if only a few sensors matter |
| `sound 4A2F all usual` | Forgets that choice |
| `sounds` | Lists your choices |
| `volume 5` | 1 to 10. The siren is always at full volume |
| `play siren` | Lets you hear `siren`, `ring` or `chime` |
| `help` | Lists all of it |

The buzzer goes on listening while you do this.

## How it fits together

![Cutaway of the remote buzzer on a wall: the speaker behind its grille with the amplifier under it, radio and button beside it, and the battery pack below with its turning bar](docs/images/cutaway.png)

![Exploded view of the remote buzzer with every part named](docs/images/exploded.png)

The pictures are drawn from the 3D model. Small details on the bought boards are simplified. Wires, the antenna, the spring contacts, the screws and the small electronic parts are not drawn.

## Parts and cost

About **₹2,595** before delivery, if you have a spare phone charger and cable. Prices were on Indian shops' pages in December 2026, and those marked "est." are our estimates. The home receiver is separate and costs about ₹3,100. One receiver serves all your sensors.

| Part | About ₹ |
|---|---|
| Seeed XIAO nRF52840 with Wio-SX1262 radio and antenna, sold as a kit ([Robocraze](https://robocraze.com/products/seeed-studio-xiao-nrf52840-module-wio-sx1262-kit-for-meshtastic)) | 1,519 |
| Speaker 40 mm, 4 Ω, 3 W, at most 23 mm high ([FlyRobo](https://www.flyrobo.in/4r-3w-40mm-mini-power-amplifier-speaker)) | 199 |
| PAM8403 amplifier board, the flat one without a volume knob, about 21 × 18 mm ([Inkocean](https://inkocean.in/products/pam8403-stereo-digital-amplifier-board-2-3w-class-d)) | 40 |
| Push button PBS-110, normally open, 7 mm thread ([FlyRobo](https://www.flyrobo.in/pbs-110-push-button-switch-press-through-green)) | 29 |
| LiPo cell 103450, 3.7 V 1800 mAh, with protection board, at most 50.5 mm long over everything ([Probots](https://probots.co.in/3-7v-1800mah-lipo-battery-103450-open-ended.html)) | 339 |
| TP4056 charger board, USB-C, with protection: B+, B−, OUT+ and OUT− pads ([Robocraze](https://robocraze.com/products/tp4056-battery-charger-c-type-module-with-protection-1)). Or our own [board with a temperature sensor](https://github.com/boodskap/lora-receiver/tree/main/hardware/battery-pack-pcb), which stops charging when the cell is too hot or cold. Nobody has made or tested that one yet | 18 |
| Magnetic spring contact pair, 2-pin ([Probots](https://probots.co.in/2p-magnetic-spring-loaded-pogo-pin-male-female-connector-socket-2-54-mm-pitch-dip.html)) | 149 |
| 2 Schottky diodes 1N5819 ([Robocraze](https://robocraze.com/products/1n5819-diode-pack-of-5), pack of 5) | 9 |
| Resettable fuse, 750 mA hold current | 10 (est.) |
| Resistors 470 Ω, 1 kΩ and 10 kΩ, a 470 µF 10 V capacitor, a green 3 mm LED | 20 (est.) |
| Screws: 3 M2.5 × 8 mm pan head, 5 M2.5 × 8 mm countersunk, 1 M3 × 16 mm pan head | 35 (est.) |
| Wall screws with plugs: 2 of 4 mm pan head, 2 of 3.5 mm countersunk | 20 (est.) |
| About 90 g of PETG filament | 105 (est.) |
| Wire, heat-shrink tube, foam and mounting tape, small cable tie, epoxy | 100 (est.) |
| USB phone charger with a BIS mark, 5 V and at least 1 A, and a USB-C cable with a straight plug | have one, or 250 (est.) |

> **The battery cell's length:** ask the shop for it or measure it before you buy several: many are 51 to 54 mm and do not fit. Never press, bend or fold a cell to make it fit. If yours is longer, take type 103048 (48 x 30 x 10 mm, about 1500 mAh) or 103040 (40 x 30 x 10 mm, 1200 mAh), also with a protection board. The battery then lasts about a sixth or a third less.

## Printing

> [!IMPORTANT]
> **Do not mix these parts with the first set, which has no `pack_lock.stl`.** There, the battery pack had no holes for its cover's screws, and the latch and the case were too weak in our simulation. Print all six parts from this version.

> [!TIP]
> Measure the speaker, the spring contacts, the boards and the battery cell before you print. If yours differ, change `speaker_d` in [`grille.part.txt`](hardware/source/grille.part.txt), `contact_l`, `contact_w` and `cable_d` in [`case.part.txt`](hardware/source/case.part.txt), and `board_l` in [`pack.part.txt`](hardware/source/pack.part.txt). The pack is made for a cell of 50 × 34 × 10 mm and leaves about 2 mm above it, because these cells vary and swell a little with age. Do not press in a larger one.

PETG or ASA, 0.2 mm layers. Nothing needs supports, and the files already lie the right way up. PLA is not a good choice, because the charger gets warm and the pack's latch bends often.

| File in [`hardware/stl`](hardware/stl) | Copies | Walls | Infill |
|---|---|---|---|
| `case.stl` | 1 | 4 | 25 % |
| `lid.stl` | 1 | 6 | 50 % |
| `grille.stl` | 1 | 4 | 60 % |
| `pack_shell.stl` | 1 | 4 | 30 % |
| `pack_cover.stl` | 1 | 4 | 60 % |
| `pack_lock.stl`, the turning bar | 1 | 4 | 60 % |

**Print the pack first and try its latch** before you print the rest. That it lets go was calculated and not tried.

[`remote_buzzer_plate.3mf`](hardware/remote_buzzer_plate.3mf) holds all six together with these settings, set to PETG, and [`remote_buzzer.step`](hardware/remote_buzzer.step) is for changing them in a CAD program. The pack is the same as in our other indoor sensors.

### Strength

Simulated in PETG at 40 °C, with a target factor of 2. These are estimates for one part each, not a test of a printed case.

| Load | Weakest part | Factor |
|---|---|---|
| 2 kg pull at the pack, bar closed | case / bar | 2.7 / 4.2 |
| 2 kg pull at the pack, bar open | case at the tabs / pack tabs / pack cover | 2.2 / 2.4 / 2.6 |
| The same, catch of the latch | pack shell | about 2.3, a rough result |
| 2 kg pull at the cable, away from the wall | lid / case | 2.5 / 6.6 |
| 2 kg pull along the cable | case | 4.6 |
| 2 kg pull at the lid | case | 8.4 |
| Its own weight for ten years | case | 18 |

A poor print can break at these loads. Not simulated: drops, hotter places, wear of the latch, wall plugs, screws and glue. The case is made for **all four wall screws**. With only the two behind the pack it was far too weak.

## Wiring

![Wiring diagram with every part named](docs/images/wiring.png)

Also as a [PDF to print](docs/wiring_diagram.pdf).

| From | To |
|---|---|
| Battery pack +, − | XIAO BAT+, BAT− pads |
| Phone charger's cable | XIAO's own USB-C socket |
| XIAO 5V, and battery pack + | Each through its own 1N5819, stripe away from it, to the 750 mA fuse |
| Fuse, GND | Amplifier 5V, GND |
| 470 µF capacitor | Amplifier 5V (+) and GND (−, the marked side) |
| D6 | 10 kΩ, and from there to the amplifier's L input |
| 1 kΩ | Between the amplifier's L input and GND |
| Amplifier L+, L− | The speaker. **Never connect either one to ground** |
| Button | D0 and GND |
| D7 | 470 Ω, then the LED's long leg. Its short leg goes to GND |

The two diodes pass on whichever voltage is higher. So the charger feeds the amplifier while it can, and the battery takes over at once when it can't. The 10 kΩ and 1 kΩ resistors bring the signal down to what the amplifier expects. Without the 1 kΩ one, speaker and amplifier are overdriven.

The radio board uses D1 to D5 and D8 to D10, so leave those free. The BAT pads are under the XIAO: solder that lead before the radio board covers them.

**Cut the D0 pin before you join the two boards.** You don't need this with the circuit board below. The radio board has its own 10 kΩ resistor and a small button on D0, and that button would also silence the buzzer.

1. With the USB socket at the top, D0 is the first pin on the left. Cut that pin of the XIAO flush with its black strip, so that it can't enter the radio board. If the strip isn't soldered yet, pull that one pin out of it instead.
2. Solder the quiet button's wire to D0 on the XIAO itself.
3. Join the boards. With no battery and no USB cable connected, measure between D0 and 3V3. The meter must not show about 10 kΩ. If it does, the pin still touches the radio board.

The program turns on the XIAO's own pull-up resistor for the button, so no other part is needed. This comes from the maker's board files and has not been measured on real boards.

## Circuit board

The pictures of the board are [at the top of this page](#remote-buzzer).

The board replaces most of the wiring above. The radio boards and the amplifier are the same bought ones, and the program does not change.

> [!IMPORTANT]
> This board has been designed and checked on a computer only. Nobody has made or tested one. Have someone qualified review it before you order it.

**Try its shape on paper first.** Print the [paper template](hardware/pcb/fabrication/remote_buzzer_paper_template.pdf) on A4 at 100 % ("Actual size"), check its rulers, stick it on card, cut it out and lay it in the printed case. It shows the outline, the screw holes and the height, not the circuit.

| In [`hardware/pcb`](hardware/pcb) | For |
|---|---|
| [`fabrication/remote_buzzer_gerbers.zip`](hardware/pcb/fabrication/remote_buzzer_gerbers.zip) | The board maker. Order 2 layers, 1.6 mm, lead-free finish |
| [`fabrication/remote_buzzer_parts_list.csv`](hardware/pcb/fabrication/remote_buzzer_parts_list.csv) and [`..._placement.csv`](hardware/pcb/fabrication/remote_buzzer_placement.csv) | Assembly. Fill in the shop's part numbers, and look at each part's direction in the maker's preview |
| [`fabrication/remote_buzzer_schematic.pdf`](hardware/pcb/fabrication/remote_buzzer_schematic.pdf) and [`..._assembly_drawing.pdf`](hardware/pcb/fabrication/remote_buzzer_assembly_drawing.pdf) | Building and reviewing |
| `remote_buzzer.kicad_pro` | Editing in KiCad 9 |

What differs from the hand wiring:

- A small MOSFET is meant to protect the XIAO from a battery that is plugged in the wrong way round. **Still check plus and minus with a meter first,** and connect the battery before USB.
- D0 is not joined to the radio board, so no pin has to be cut. **Never plug the radio board straight onto the XIAO here.**
- The diodes are SS14, the flat version of the 1N5819.

| Plug | Pins |
|---|---|
| BATTERY, JST PH 2-pin | + and −, from the contacts in the case |
| AMP, JST XH 3-pin | 5V, G (ground) and IN (the amplifier's L input) |
| LID, JST XH 4-pin | B and G for the button, L+ and G for the light. The 470 Ω resistor is on the board |

The speaker is still soldered to the amplifier, and never to ground.

1. Solder the small parts, or have the board maker do it. Then solder the sockets.
2. Solder a short stiff wire to each BAT pad under the XIAO, standing straight down. Plus and minus are marked on the XIAO and on the board. Put the XIAO on with the wires through the two inner holes. Check that they don't touch each other or anything else, solder the 14 pins and then the two wires, and cut them to 2 mm or less.
3. Solder two rows of 7 pins for the radio board. Plug it on **face down, with its button at the end marked BUTTON**. The wrong way round puts the supply on the wrong pins. Fit the antenna.
4. Before the battery goes anywhere near, check with a meter that BAT+ and GND, 3V3 and GND, and 5V and GND are not joined.
5. First power it from USB only, and load the program. Then unplug USB, check the battery's polarity with a meter, and plug the battery in.

In the case, the board sits on three posts with **M2 × 5 mm** screws. Longer ones can come through the floor. The cable's place is the same for both ways to build it. In the 3D model the board touches nothing but its posts. We could not confirm the height of the radio board's sockets (8.5 mm assumed), so measure your kit before you order.

## Loading the firmware

The program loads from the Arduino IDE over USB-C. **Fit the antenna before you power the radio.**

1. In Preferences, add this board address: `https://files.seeedstudio.com/arduino/package_seeeduino_boards_index.json`
2. In Boards Manager, install **Seeed nRF52 Boards**. In Library Manager, install **RadioLib 8.0.0**.
3. Open `firmware/remote_buzzer`, choose **Seeed XIAO nRF52840**, and upload. If the port does not appear, press the reset button twice quickly.

**Then give it the key of your home, the same as your sensors.** The buzzer hears sensors that have your home's key, and new ones that still speak with the key published in this repository. On the receiver's page, open **Add a sensor** and press **Show the line**. With the buzzer on USB, open the Serial Monitor, with line ending "New Line", send that line, and close the Serial Monitor again. **Without it the buzzer stays silent for every sensor that has the home's key.**

Once the buzzer has heard a sensor with the home's key, it no longer believes the published one for that sensor. But anybody nearby could still pose as a new sensor and set the buzzer off. To rule that out, change the 16 numbers of `LINK_KEY` in [`config.h`](firmware/remote_buzzer/config.h) before you upload. The buzzer then hears only sensors that have your home's key.

## Putting it together

![Inside of the case: the speaker on the left, the radio and the cable's plug on the right, the button between them](docs/images/inside.png)

1. Glue the spring half of the contacts into the case's tower, with its wires led out through the opening.
2. Wire the pack: cell red to B+, black to B−, OUT+ and OUT− to the flat half of the contacts. Keep the cell's bare wires apart all the time, and do not solder onto the cell itself.
3. **Before you glue the pack's contacts, check with a meter that plus meets plus, and that the magnets attract.** Let this half find its place on the other one, and then glue it. Screw on the pack's cover, and charge the pack through its own USB-C socket until its light shows that it is full.
4. Try everything on the table first, with the speaker lying free. A press of the button should give two rising beeps when the receiver is on.
5. Glue the speaker's rim into the grille with a few dots of epoxy. Keep the glue off the cone. Thin foam tape between the two stops rattling.
6. Push the grille into the ring on the lid and fix it with three dots of glue. Lead the speaker's wires inside.
7. Fit the button and the light into the lid. A drop of glue holds the light.
8. Stick the amplifier flat to the floor under the speaker's place. It must stay below 6 mm there. Screw in the circuit board, or stick the hand-wired radio down with its USB socket toward the cable slot. Keep the antenna flat along a side wall, away from the battery and the speaker's magnet.
9. For a wall, screw the case on now with **all four screws**: two 4 mm pan head screws behind the pack, and two 3.5 mm countersunk ones at the ends of the electronics bay. It can also lie on a shelf.
10. Plug the cable into the XIAO, lay it into the slot, and put a cable tie round it just inside the wall, so that it cannot be pulled out. Screw the lid on with five screws.
11. Screw the turning bar onto the lid with the M3 × 16 screw, just tight enough that it still turns by hand but does not turn by itself. Turn it aside, away from the speaker.
12. Put the pack's two tabs into the slots, and press the other end down until it clicks. **Turn the bar over the pack.**
13. Pull at the pack and at the cable with about 2 kg before you trust it. Nothing may crack or come loose.

## Finding a good place

A sensor sends only as strongly as the **receiver** needs. If the buzzer is much farther away from the sensor, or behind more walls, it can miss reports that the receiver gets.

1. Put the buzzer nearer to the receiver than to the far end of the house, if you can.
2. Trigger each sensor that matters, and check that the buzzer sounds.
3. After a day, type `heard` over USB. It counts what was missed for each sensor. Above 0 dB is a comfortable signal. Below about −10 dB, look for a better place.

Two low beeps mean that three reports of one sensor in a row were missed. A single report that neither the buzzer nor the receiver heard goes unnoticed. If three regular ones are missing, you hear the [three falling notes](#a-sensor-that-went-silent).

**Check it once a month:** press the call button, or wet the leak sensor. The buzzer's own button tests its speaker and its link to the receiver, but not whether it hears your sensors.

## Settings on the receiver

The buzzer has its own card on the [LoRa Receiver](https://github.com/boodskap/lora-receiver)'s web page. It gets new settings at its next report, within ten minutes, or at once if you press its button while nothing sounds.

| Name | First value | Meaning |
|---|---|---|
| `period_s` | 600 | Time between its own reports. A shorter time brings settings sooner |
| `buzzer` | 1 | 0 lets only the siren sound, for quiet nights. `switch_on` still rings |
| `switch_on` | 0 | 1 makes it ring until somebody presses the button, which sets it back to 0 |

It reports `mains_on`, `switched_on` and its battery.

### What the sounds and the light mean

| Sound | Meaning |
|---|---|
| Two rising beeps after a press | The speaker works, and the receiver answered |
| One low beep after a press | The receiver did not answer, or this can't be done |
| Three falling beeps after a long press | This one stays silent from now on |
| Three falling notes, again and again | A sensor [went silent](#a-sensor-that-went-silent). Look at its battery |
| Two low beeps | Reports of a sensor were missed. Look for a better place |
| Two short beeps every ten minutes | The battery is low and there is no power |

| Light | Meaning |
|---|---|
| Blinks fast | It is sounding |
| A flash every two seconds | It is quiet, but a sensor still says yes, or one that people count on went silent |
| A single flash | It heard a sensor |
| On all the time | The radio does not work |

## Using a LoRaWAN gateway

LoRaWAN messages are encrypted for the network server, so the buzzer **can't listen to LoRaWAN sensors by itself**. Instead, it waits for a message from your network server, and you decide there when to send one. It listens all the time (Class C), so it should ring within seconds. The firmware is set to India's IN865 band.

1. Over USB, type `show` to see the DevEUI. Register it on your network server as an OTAA device, **Class C**, LoRaWAN 1.0.4 with regional parameters RP002-1.0.4, and then type the following and close the Serial Monitor:
   ```
   joineui 0000000000000000
   appkey  <the 32 digits from the network server>
   link lorawan
   ```
2. Paste [`lorawan/payload_formatter.js`](lorawan/payload_formatter.js) into the network server, for uplinks and downlinks.
3. To make it ring, send a downlink on port 1: `{"switch_on": 1}`. `{"switch_on": 0}` stops it, and so does its button. `{"link": "receiver"}` goes back to the home receiver.

This part has not been tried with a real gateway.

## Battery

With the charger, the battery only waits. Without it, listening all the time takes about 18 mA by our calculation (10 for the idle amplifier, 5 for the radio, the rest for the chip). From about 1500 usable mAh that is **about three days**, less while it sounds and for an ageing cell. This is not measured. It beeps when the battery gets low, and then **goes silent**.

So this is not a product for battery alone. The XIAO recharges the pack with about 100 mA, which takes most of a day after a long power cut and may stop before the pack is full. Charging the pack through its own USB-C socket is faster. To take it out, turn the bar aside, press the button at the pack's end toward the pack, and lift that end. To put it back, tabs in first, press the other end down until it clicks, and turn the bar over it again.

> [!WARNING]
> - Charge the pack where you can see it, on a hard surface, at room temperature, and never beside a gas cylinder. Its charger board gets warm, so keep the slots open.
> - The pack stays on a charger all the time. Look at it every few months. If it bulges or its cover no longer sits flat, stop using it.
> - Do not use a swollen, dented or unprotected cell.
> - Do not carry a loose pack with keys or coins. Its contacts are live.
> - Some of these charger boards do not charge from a USB-C to USB-C cable. A USB-A to USB-C cable works.

## More cautions

- **We have not measured how loud it is.** Check that you hear it in the rooms where it matters, with doors closed. Do not hold it to your ear.
- **A press of the button tells nobody.** The person who called does not learn that you heard it.
- **It can't tell you which sensor it was,** only what kind of news. The receiver's web page shows it.
- **It hears the home radio link only,** and not while it sends its own report, about a second every ten minutes. Sensors that you switch to LoRaWAN are silent for it.
- **Keep the receiver.** Sensors expect its answer. Without one they send each report three times, and their batteries empty sooner.
- **In a power cut** the buzzer and the battery sensors go on, but the receiver may not.
- **Uploading a new program** has to finish within two minutes, because a watchdog starts the chip again when the program stops. Pressing reset twice avoids that.
- **Privacy.** Reports on the home link are signed, so they cannot be forged without your key, but they are not encrypted. Somebody who recorded old reports could play them again after the buzzer was restarted, and make it sound.
- **Radio rules.** The home link uses 865.4 MHz, in India's licence-exempt 865 to 868 MHz band. Other countries have other rules.

## Packaging

![The open box from above, with the remote buzzer and its parts in their thermocol pockets](docs/images/packaging_open.png)

A snug cardboard box, 200 x 135 x 75 mm inside, with pockets cut from flat thermocol (EPS) sheets. [`packaging`](packaging) has the cutting files, full-size paper patterns and a packing guide, with notes on sending the battery. It is a design: nothing has been cut or drop-tested yet.

## To make this a product

It is meant as a starting point that a company can take further.

- **Test first:** reception in real homes with many sensors, loudness in the next room, how the speaker sounds in this case, heat with the charger always on, battery time, and months of standing on charge.
- **Make delivery certain:** let the receiver send news to the buzzer and wait for its answer, so that a lost report is repeated. This is the biggest step.
- **Say more:** spoken names from a small memory chip, or a display.
- **Simplify it:** one circuit board with its own certified radio module and the amplifier on it, an amplifier that switches off between sounds (the largest part of the battery use), and a charger made for standby use.
- **Make choosing easier,** on the receiver's web page or in an app instead of over USB.
- **Look into:** WPC equipment type approval for the radio, BIS registration for the cell (IS 16046 Part 2) and the charger, UN 38.3 for shipping the cells, and the rules for battery and electronic waste. If it is to sound for smoke, gas or medical calls, the standards for those systems apply, and they ask for much more than this. Rules change, so ask for the current list.

## Using the listening code elsewhere

A wall display, a light or a siren can listen in the same way. Copy three files that know nothing about buzzers:

| File | What it does |
|---|---|
| `sensor_link.h` | The radio messages |
| `listener.h` | Receives them with RadioLib on any SX1262 radio, and checks their signature. It never sends |
| `heard_sensors.h` | Remembers each sensor's last report, sorts out repeated and old ones, counts what was missed, and tells which ones went silent. No Arduino code |

```cpp
Listener listener(radio, IRQ_PIN);  // the radio is set up as in config.h
HeardSensors heard;

void setup() { /* set up the radio */ listener.start(); }

void loop() {
  static Listener::Message m;
  if (!listener.next(m)) return;
  if (m.isReport) {
    if (const HeardSensor* s = heard.report(m.report, m.snrDb, m.rssiDbm, millis())) show(*s);
  } else {
    heard.answer(m.answer, millis());  // notices reports that were missed
  }
}
```

## In this repository

| Folder | What is in it |
|---|---|
| [`firmware/remote_buzzer`](firmware/remote_buzzer) | The program. `sounds.h` decides what sounds and for how long. `sensor_node.h` and `sensor_link.h` are shared with other sensor products and come from the [receiver's repository](https://github.com/boodskap/lora-receiver) |
| [`lorawan`](lorawan) | Payload formatter for The Things Stack and ChirpStack |
| [`hardware`](hardware) | STL, 3MF and STEP files, and the source of the 3D model in `source` |
| [`docs`](docs) | Wiring diagram and pictures |
| [`tests`](tests) | Checks that need no hardware: `tests/run.sh` |
| [`packaging`](packaging) | Cardboard box and thermocol insert: cutting files, paper patterns and the packing guide |

## License

[MIT](LICENSE). The program uses [RadioLib](https://github.com/jgromes/RadioLib), which has an MIT license too.
