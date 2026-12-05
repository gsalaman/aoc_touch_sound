# Requirements:

##  Overview
There are 6 touch panels.  Each touch panel is connected to micro-controller, and triggers a custom sound.  This sound continues to loop until:
* if a new sound is selected, we'll play that one
* if the current sound is selected, it will stop.

In addition, there is a 5 minute "timeout" interface which stops the sounds in the event of inactivity.

##  Touch Interface
We'll be using the QT1010 capacitive touch panel connected to a piece of copper tape embedded behind a sticker, inside of the door.

##  Sound Interface
We'll use the YX5300 as a sound controller.  This will be hooked up to the serial interface on our microcontroller.
  
##  Power
This project will be powered via a standard wall-wart (110v)

##  Microcontroller selection
Must be Arduino capable.  Going with the ATTINY84 for cost.
