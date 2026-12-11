#!/system/bin/sh
# nikel: blank the backlight in charger mode so the SoC can suspend and the
# device stays cool while charging (the off-charging UI kpoc_charger crashes
# on this MTK fb0). Wait for the display driver's late_resume to finish first.
sleep 5
echo 0 > /sys/class/leds/lcd-backlight/brightness