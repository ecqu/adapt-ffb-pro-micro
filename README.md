# adapt-ffb-pro-micro
In this repo i have put my tinkering with the adapt-ffb-joy, 32u4 pro micro 5v 16Mhz pcb designs for adapter, 3d model for rudimentary case.
continued with rp2040 at https://github.com/ecqu/sidewiber



Collection of bits from my travels:

MS Sidewinder Force Feedback Pro to 32u4 Pro Micro 5V Pinout for adapt-ffb-joy

| FFP Pin No | FFP Wire Color | Gameport Pin | 32u4 Pin | Pro Micro Pin | Series Resistor |
|---|---|---|---|---|---|
| 1 | Red | 1 | VCC | VCC | - |
| 2 | Black | 4, 5 | GND | GND | - |
| 3 | Light Blue | 12 | PD3 | TXO | 220R |
| 4 | nc | - | - | - | - |
| 5 | Purple | 2 | PD0 | D3 | - |
| 6 | Dark Blue | 7 | PB1 | D15 | - |
| 7 | Green | 10 | PB2 | D16 | - |
| 8 | Yellow | 14 | PB3 | D14 | - |
| 9 | White | 11 | PB4 | D8/A8 | 2k2 |
| 10 | Shield | Shield | - | - | - |
| 11 | Gray | 3 | PB5 | D9/A9 | 2k2 |


List of some SideWinder devices:

       PartNo Model name                            Type                Connector
        91853 SideWinder                            Joystick            Gameport, older
        96679 SideWinder                            Joystick            Gameport, older Black button
        63545 SideWinder 3D Pro                     Joystick            Gameport, older
        97462 Sidewinder 3D Pro Plus                Joystick            Gameport, no FFB
        96755 SideWinder Force Feedback Pro         Joystick            Gameport
    X03-57540 SideWinder Precision Pro              Joystick            Gameport/Dongle USB on newer, no FFB
    X05-92622 SideWinder Force Feedback 2           Joystick            USB
    X05-63776 SideWinder Force Feedback 2           Joystick            USB
    X05-63511 SideWinder Precision 2                Joystick            USB, no FFB
    X05-92624 SideWinder Presision 2 Joystick       Joystick            USB
    X08-58015 SideWinder Presision 2 Joystick       Joystick            USB
    X05-92626 SideWinder Joystick                   Joystick            USB
    X05-63895 SideWinder Joystick                   Joystick            USB
    X08-59073 SideWinder Joystick                   Joystick            USB
    X03-65738 SideWinder Force Feedback Wheel       Wheel               Gameport (Dongle USB?)
    X03-65739 SideWinder Pedals                     Pedals              PS/2
    X04-97607 SideWinder Force Feedback Wheel       Wheel               USB
    X08-58087 SideWinder Force Feedback Wheel       Wheel               USB (Red)
    x04-74734 Precision Racing Wheel                Wheel               USB
    X04-74735 SideWinder Pedals                     Pedals              RJ11
        90873 SideWinder game pad                   Gamepad             Gameport
    X03-57019 SideWinder Freestyle Pro              Gamepad             Gameport
    X03-57019 SideWinder Sensor Game Device         Gamepad             Gameport/Dongle USB
        98427 SideWinder Devices Only               Dongle              Gameport/USB
    X08-09336 SideWinder Game Pad                   Gamepad             USB
    X04-74732 SideWinder Dual Strike                Gamepad             USB
    X08-59063 SideWinder Game Pad USB               Gamepad             USB
    X04-63237 SideWinder Game Pad Pro               Gamepad             USB
    X04-97602 SideWinder Plug & Play Game Pad       Gamepad             USB
    X05-92630 SideWinder Strategic Commander        Gamepad*            USB
    X05-92882 SideWinder Game Voice                 Headset             USB, 3.5mm
    X817172-001 Sidewinder X6 keyboard              Keyboard            USB


    

    
Left handed handle for FFP (probably fits 3D Pro Plus, Precision Pro): https://www.thingiverse.com/thing:6508446
