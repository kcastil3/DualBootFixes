# Repository
This repository is series of scripts/tools deisgned to make life in Linux easier. There is an emphasis on using local language-model tools for 
programming, but not all files in this repo will directly pertain to the user of AI.

## copy_bluetooth_config_from_windows.c
This project exists to assist those using a single device to boot both Windows and Linux operating systems with maintaining
bluetooth pairs.

When pairing a bluetooth device from your PC, the same Bluetooth MAC Address is used regardless of your operating system. But the pairing database is
specific to each OS. So, when you pair the same device to your PC in a different operating system, you invalidate the credentials stored by the other OS.

### setup

This is the simplest solution given my current setup, which has my Windows file system mounted and reable by my Linux OS, and only has two OS's installed on the harddrive. If you are reading this and you have more than two OS installed on your PC, or do not want to set up a mount then this tool is not for you. 

Install libhivex-dev to interact with your Windows SYSTEM mnt programatically.
Install chntpw to interact with your Windows mnt directly and troubleshoot should this script fail.
	sudo apt install chntpw
