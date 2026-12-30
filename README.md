# Purpose
This project exists to assist those using a single device to boot both Windows and Linux operating systems with maintaining
bluetooth pairs.

When pairing a bluetooth device from your PC, the same Bluetooth MAC Address is used regardless of your operating system. But the pairing database is
specific to each OS. So, when you pair the same device to your PC in a different operating system, you invalidate the credentials stored by the other OS.

# Setup

This is the simplest solution given my current setup, which has my Windows file system mounted and reable by my Linux OS, and only has two OS's installed on the harddrive. If you are reading this and you have more than two OS installed on your PC, or do not want to set up a mount then this tool is not for you. 


Install chntpw to interact with your Windows mnt.
	sudo apt install chntpw
