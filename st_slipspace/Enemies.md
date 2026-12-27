# Redead

## emAIUnits
0x13 - Scream
0x16 - Idle
0x1C - Walk
0x21 - Grab
0x22 - Turn
0x27 - throw release
0xE - Idle out of walk


## Variables
LA-Bit 12 - When enabled, scream is not allowed
LA-Float 7 - Used by module; indicates if target was stunned when they were grabbed
LA-Float 13 - Mash timer, every mash reduces by 8 frames, independent of LA-Float 15 (https://www.ssbwiki.com/Grab#Grab_time)
LA-Float 14 - Related to how quickly mashing breaks you free from grab?
LA-Float 15 - Maximum time for targets to be grabbed before release
LA-Float 16 - Mash timer when target is stunned, works like LA-Float 13 but only applies to stunned targets

## Actions
0x7 - Idle
0x10 - Walk
0xC - Latched onto target
0xE - Released from target
0x15 - Grab attack

## Weaknesses
Normal      1.0
Slash       1.0
Electric    1.5
Ice         1.5
Fire        1.5
Grass       1.0
Water       1.0
Dark        0.5
Aura        1.0
Direct      1.0
Indirect    0.7

# Topi

## emAIUnits
0x17 - Turning
0x18 - Idle
0x11 - Turning
0x16 - Walking
0x1F - Sliding

## Variables
LA-Bit 6 - When enabled, Topi cannot switch states/actions (used to make sure he doesn't interrupt his slide)

## Actions
0x10 - Slide

## TargetAreas
2 - Search area to start sliding toward target
3 - Search area to turn around
6 - Search area to start walking toward target

## Weaknesses
Normal      1.0
Slash       1.0
Electric    1.0
Ice         0.5
Fire        2.0
Grass       1.0
Water       0.75
Dark        1.0
Aura        1.0
Direct      1.0
Indirect    1.0