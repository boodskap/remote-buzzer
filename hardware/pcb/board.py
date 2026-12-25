"""Remote buzzer board. x and y are the case's own (as in case.part.txt)."""
from boardkit import Board, run
b = Board("remote_buzzer", "Remote buzzer board",
          outline=[(-25.0, 41.7), (-11.2, 41.7), (-11.2, 51.1, .5), (0.3, 51.1, .5), (0.3, 41.7), (32.2, 41.7), (32.2, 48.1, .3), (38.6, 48.1),
                   (38.6, 79.2), (18.6, 79.2), (18.6, 70.6, .5), (0.3, 70.6), (0.3, 62.8, .5), (-25.0, 62.8)],
          radius=0.6, holes=[(29.6, 43.9, 2.2), (-21.0, 43.9, 2.2), (-20.2, 59.6, 2.2)],
          notes=["Pins as in remote_buzzer.ino: D6 sound, D0 quiet button to GND (pull-up inside the XIAO), D7 light.",
                 "The amplifier stays a bought PAM8403 board. The speaker is wired to that board only, never to GND."])
b.core(xiao=(10.6, 59.5), wio=(29.2, 59.5), rot=0, d0="BUTTON", d6="SOUND", d7="LIGHT")
b.battery(plug=(-22.0, 49.8), fet=(-14.8, 44.0), res=(-14.8, 47.4))
b.radio_caps(c10u=(25.6, 62.0), c100n=(25.6, 58.6))
B = "Amplifier supply: charger or battery, through a fuse"
b.add("D1", "Diode:1N5819", "Diode_SMD:D_SMA", "SS14", {1: "OR_PWR", 2: "+5V"}, (13.0, 44.9), 0, "SS14", "Schottky diode 40 V 1 A, SMA (1N5819 type)", B)
b.add("D2", "Diode:1N5819", "Diode_SMD:D_SMA", "SS14", {1: "OR_PWR", 2: "BAT+"}, (4.9, 44.9), 180, "SS14", "Schottky diode 40 V 1 A, SMA (1N5819 type)", B)
b.add("F1", "Device:Polyfuse", "Fuse:Fuse_1812_4532Metric", "750mA", {1: "OR_PWR", 2: "AMP_PWR"}, (21.4, 44.9), 0, "750 mA hold, 6 V or more, 1812", "Resettable fuse, holds 750 mA, 1812", B)
b.add("C3", "Device:C_Polarized", "Capacitor_THT:CP_Radial_D8.0mm_P3.50mm", "470uF 10V", {1: "AMP_PWR", 2: "GND"}, (-5.3, 56.6), 0, "470 uF 10 V, 8 mm", "Electrolytic capacitor 470 uF 10 V, 8 mm, at most 12 mm high", B)
B = "Sound to the amplifier board"
b.res("R2", "10k", {1: "SOUND", 2: "AMP_IN"}, (32.6, 58.6), 0, block=B)
b.res("R3", "1k", {1: "AMP_IN", 2: "GND"}, (32.6, 55.2), 0, block=B)
b.jst("J2", "XH", 3, "AMP", {1: "AMP_PWR", 2: "GND", 3: "AMP_IN"}, (-13.4, 59.1), 270, {1: "5V", 2: "G", 3: "IN"}, B)
B = "Button and light in the lid"
b.res("R4", "470", {1: "LIGHT", 2: "LIGHT_OUT"}, (32.6, 62.0), 0, block=B)
b.jst("J3", "XH", 4, "LID", {1: "BUTTON", 2: "GND", 3: "LIGHT_OUT", 4: "GND"}, (26.0, 74.0), 0, {1: "B", 2: "G", 3: "L+", 4: "G"}, B)
run(b)
