# Keypad


## reading a raw input
The keypad is fully interrupt-driven
TODO: document the syscode/syscomm.c and seperate out the logic into a HAL

## T9 input algorithim

Through observation i recognized these rules for T9
1) if you press a key you get the first character for the given key
2) if you press it multiple times in succession you get the next character for that button and it wraps around
3) after ~2s the key gets "confirmed" and you are able to press the same key to repeat a character
4) if you press a different key the previous input instantly gets confirmed

## T9 implementation
To implement these rules i made some look-up-tables(LUT) to loop through and wrap-around by mutating a int pointer and returning the character

The countdown of 2s is implemented by sleeping and waking up the task

TODO: clarify or eliminate this seperation
These then get sent to the `input_write_box[]` using `xQueueSend()`
