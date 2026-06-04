Tool forked from KA's SDK example for calibrating linux firmware panel. Can also capture images using this software. Not gonna lie, it's kinda janky but it's pretty easy to see how it works looking through test.cpp. 

How to use;
    pre-requisites;
        connect KA panel to the computer running this software, and configure the network interface card as follows;
            manual/static IPv4 
            address = 10.0.0.1
            subnet mask = 255.255.255.252
            gateway = 10.0.0.2    

    1. running "make" will compile the example software for x86 arch (laptop or desktop) 
    2. run the software by running "./test" no other arguments needed. 
    3. it'll start and try to connect to the ka panel
    4. once connected to the panel, it'll ask you whether you want to capture full-res or downsampled images (the resolution you select here also applies to the calibrations you perform)
        press enter key to select full res. or press "d" then press enter to select downsampled.
    5. once you select the resolution, it'll ask if you want to perform calibrations (offset, flat then alignment) you can press enter to perform these calibrations, or press "s" then enter to skip each of them. (the calibrations are set to automatically take 8 images immediately after you press enter) and the exposure/integration-time is set in code (I'll try to update this where you can set it at run-time.)
        Note; if you don't have existing calibration-files, you'll need to either copy them into the same directory this is running from, or perform calibrations.
            Once you have calibration-files, it's a good idea to back them up somewhere because if you press the wrong key to perform a calibration, it'll overwrite the existing calibration-files.
    6. So if you've either performed calibrations while running the software, or there are existing calibration files (named what the software expects for the resolution you've selected) then you can capture an image from the panel with calibrations applied. This option will come up next after alignment calibration. it'll ask if you want to capture an image, or skip. there's another prompt after this asking how many images you want to capture. after entering this number and pressing enter it'll immediately start capturing images, then the software will stop running when it's finished capturing.

    7. calibrations and captured images are saved to the same directory you're running this from.


 
