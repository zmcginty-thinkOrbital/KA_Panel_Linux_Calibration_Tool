#include <cstdio>
#include <chrono>
#include <thread>
#include <stdexcept>
#include <fstream>
#include <string>
#include <filesystem>
#include <iostream>
#include <iomanip>

#include "sdk.hpp"

class TimeDeltaPrinter
{
    public:
        TimeDeltaPrinter() : firstCall(true) {}

        void mark(const char* label = "Call", bool print = true)
        {
            using namespace std::chrono;
            auto now = high_resolution_clock::now();

            if (firstCall) {
                if(print)
                    std::cout << label << ": initial call" << std::endl;
                firstCall = false;
            } else {
                auto delta = duration_cast<microseconds>(now - lastTime).count();
                double seconds = static_cast<double>(delta) / 1'000'000.0;
                if(print){
                    std::cout << label << ": " 
                        << std::fixed << std::setprecision(6) 
                        << seconds << " seconds " << std::endl;
                }
            }

            lastTime = now;
        }

    private:
        bool firstCall;
        std::chrono::high_resolution_clock::time_point lastTime;
};

volatile static bool captureDone = false;
volatile static bool windowUpdated = false;
volatile static bool captureCancelled = false;
volatile static bool captureStarted = false;
volatile static bool samplingStatusReceived = false;
volatile static bool samplingStatus = false;	//0 = full-size, 1 = downsampled
volatile static bool offsetCalibrationBuffered = false;  //keeping track of whether we just performed an offset-calibration; if we did we don't need to pass a filename to flat-cal
volatile static bool flatCalibrationBuffered = false;  
volatile static bool alignmentCalibrationBuffered = false;  

static int calibrtion_dr_image_id = 0;      // 1 = offset, 2 = flat, 3 = alignment 

static TimeDeltaPrinter timer;

void __stdcall callback(int op, int counter,void *userdata, int dsize);

static bool saveData(unsigned char *data, int size, const std::string &filename){
    if (!data || size <= 0) return false;

    // Make sure the parent folder exists (ignore errors if it already does)
    std::error_code ec;
    std::string actualFileName = filename;
    std::filesystem::path p(actualFileName);
    if (!p.parent_path().empty())
        std::filesystem::create_directories(p.parent_path(), ec);

    std::ofstream out(actualFileName, std::ios::binary | std::ios::trunc);
    if (!out) return false;

    out.write(reinterpret_cast<const char*>(data),
            static_cast<std::streamsize>(size));
    out.close();
    return out.good();  // true if write+close succeeded
}

static void waitTillConnected(void){
    while(!getConnectionStatus()){
        printf("waiting for connection ....\n");
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    return;
}

static void getCalibrationStatus(void){
    try{
        printf("offset calibration status: %s\n",offsetCalibrateStatus()?"yes":"no");
        printf("flat calibration status: %s\n",flatCalibrateStatus()?"yes":"no");
        printf("alignment calibration status: %s\n",alignmentCalibrationStatus()?"yes":"no");
    }
    catch(const std::exception& e){
        printf("offset capture failed, %s\n",e.what());
    }
    return;
}

static void set_xray_window(uint64_t window){
    printf("setting xray window of %lu\n",window);
    try{
        windowUpdated = false;
        setIntegrationTime(window);
        while(!windowUpdated);
    }
    catch(const std::runtime_error &e){
        printf("operation failed (%s)\n",e.what());
    }
    return;
}

static void perform_offset_calibration(int frames, bool saveIndividual){
    printf("performing offset calibration with %d frames and %s\n",frames,saveIndividual?"saving individual frames":"not saving individual frames");
    captureDone = false;
    // Don't need to check if we're downsampling or not, since we don't need to pass any existing calibration-files to do offset-cal
    offsetCalibrate(frames,saveIndividual);
    while(!captureDone);
}

static void perform_flat_calibration(int frames, bool saveIndividual, const char *offsetFile){
    printf("performing flat calibration with %d frames and %s\n",frames,saveIndividual?"saving individual frames":"not saving individual frames");
    captureDone = false;
    flatCalibrate(frames,saveIndividual,offsetFile);
    while(!captureDone);
}

static void perform_alignment_calibration(bool saveIndividual, const char *offsetFile, const char *flatFile){
    printf("performing alignment calibration and %s\n",saveIndividual?"saving individual frames":"not saving individual frames");
    captureDone = false;
    alignmentCalibrate(saveIndividual,offsetFile,flatFile);
    while(!captureDone);
}


static void execute_sampling_toggle_test(void){
    try{
        samplingStatusReceived = false;
        std::string input;

        // Printing downsampling status before possibly changing it (so we can see it change)
    	if(samplingStatus == 0) {
    		std::cout << "Sampling Status (Pre-Toggle) = Full-Size\n"; 
    	}
    	else if(samplingStatus == 1) {
    		std::cout << "Sampling Status (Pre-Toggle) = Downsampled\n"; 
    	}


        // Select Full-Size or Downsampled
        /////////////////////////////////////////////////////////////////////////////////////////////////////
    	std::cout << "Press [Enter] to capture full-size images/calibrations, or type 'd' and press [Enter] for downsampled images/calibrations: ";
    	std::getline(std::cin, input); 
    	if (input.empty()) {
    		std::cout << "Full-Size Images Selected\n";
    		if(samplingStatus == 1) {
    			std::cout << "WE SELECTED FULL SIZE, BUT STATUS STILL READS DOWNSAMPLED. WTF??\n";
            		samplingStatusReceived = false;
    			toggleFrameDownsampling();
            		while(!samplingStatusReceived);		//We should have received the new status... Should we double check it????
    		}
    	} 
    	else if (input == "d" || input == "D") {
    		std::cout << "Downsampling selected\n";
    		if(samplingStatus == 0) {	// we're still in full-size and need to 
    			std::cout << "WE SELECTED DOWNSAMPLED, BUT STATUS STILL READS FULL SIZE. WTF??\n";
            		samplingStatusReceived = false;
    			toggleFrameDownsampling();
            		while(!samplingStatusReceived);		//We should have received the new status... Should we double check it????
    		}
    	} 
    	else {
    		std::cout << "Invalid input. Proceeding by default.\n";
    	}

        // Checking downsampling status after possibly changing it.
    	if(samplingStatus == 0) {
    		std::cout << "Sampling Status (Post-Toggle) = Full-Size\n"; 
    	}
    	else if(samplingStatus == 1) {
    		std::cout << "Sampling Status (Post-Toggle) = Downsampled\n"; 
    	}


        // Offset-Calibration
        /////////////////////////////////////////////////////////////////////////////////////////////////////
    	std::cout << "Press [Enter] to perform Offset Calibration, or type 's' and press [Enter] to skip: ";
    	std::getline(std::cin, input); 
    	if (input.empty()) {
    	std::cout << "Performing Offset Calibration\n";
    		perform_offset_calibration(8,true);
            calibrtion_dr_image_id = 1;      // 1 = offset, 2 = flat, 3 = alignment 
            offsetCalibrationBuffered = true;
    	} 
    	else if (input == "s" || input == "S") {
    		std::cout << "Skipping Offset Cal\n";
            offsetCalibrationBuffered = false;  // TODO: probs don't need to set this since it defaults to false...
    		// Place your "skip" logic here
    	} 
    	else {
    		std::cout << "Invalid input. Proceeding by default.\n";
    	}


    	getCalibrationStatus();
    

        // Flat-Calibration
        /////////////////////////////////////////////////////////////////////////////////////////////////////
    	std::cout << "Press [Enter] to perform Flat Calibration, or type 's' and press [Enter] to skip: ";
    	std::getline(std::cin, input); 
    	if (input.empty()) {
    	    std::cout << "Performing Flat Calibration; grabbing 8 images\n";
            flatCalibrationBuffered = true;
            calibrtion_dr_image_id = 2;      // 1 = offset, 2 = flat, 3 = alignment 
            if(offsetCalibrationBuffered) {      
    		    perform_flat_calibration(8,true,""); // Pass in blank string for offset-cal filename, cause it to use the one we just generated.
            }   
            else {
                if(samplingStatus == 0) {       //Adding handling for saving full-size and downsampled images
    		        perform_flat_calibration(8,true,"offsetcalibrationdata.file");
                }
                else if(samplingStatus == 1) {
    		        perform_flat_calibration(8,true,"reducedoffsetcalibrationdata.file");
                }
            }
    	} 
    	else if (input == "s" || input == "S") {
    		std::cout << "Skipping Flat Cal\n";
            flatCalibrationBuffered = false;
    		// Place your "skip" logic here
    	} 
    	else {
    		std::cout << "Invalid input. Proceeding by default.\n";
    	}
    
    	getCalibrationStatus();
    

        // Alignment-Calibration
        /////////////////////////////////////////////////////////////////////////////////////////////////////
    	std::cout << "Press [Enter] to perform Alignment Calibration, or type 's' and press [Enter] to skip: ";
    	std::getline(std::cin, input); 
    	if (input.empty()) {
        	std::cout << "Performing Alignment Calibration\n";
            alignmentCalibrationBuffered = true;
            calibrtion_dr_image_id = 3;      // 1 = offset, 2 = flat, 3 = alignment 
            if(offsetCalibrationBuffered && flatCalibrationBuffered) {  // we just performed both offset and flat, so we don't have to pass any existing filenames to alignment-cal
     		    perform_alignment_calibration(true,"","");
    	
            }
            else if(offsetCalibrationBuffered && !flatCalibrationBuffered) {  
                if(samplingStatus == 0) {       //Adding handling for saving full-size and downsampled images
     		        perform_alignment_calibration(true,"","flatcalibrationdata.file");
                }
                else if(samplingStatus == 1) {
     		        perform_alignment_calibration(true,"","reducedflatcalibrationdata.file");
                }
            }
            else if(!offsetCalibrationBuffered && flatCalibrationBuffered) {  
                if(samplingStatus == 0) {       //Adding handling for saving full-size and downsampled images
     		        perform_alignment_calibration(true,"offsetcalibrationdata.file","");
                }
                else if(samplingStatus == 1) {
     		        perform_alignment_calibration(true,"reducedoffsetcalibrationdata.file","");
                }
            }
            else {
                if(samplingStatus == 0) {       //Adding handling for saving full-size and downsampled images
     		        perform_alignment_calibration(true,"offsetcalibrationdata.file","flatcalibrationdata.file");
                }
                else if(samplingStatus == 1) {
     		        perform_alignment_calibration(true,"reducedoffsetcalibrationdata.file","reducedflatcalibrationdata.file");
                }
            }
        } 
    	else if (input == "s" || input == "S") {
            alignmentCalibrationBuffered = false;
    		std::cout << "Skipping Alignment Cal\n";
    		// Place your "skip" logic here
    	} 
    	else {
    		std::cout << "Invalid input. Proceeding by default.\n";
    	}
    
    	getCalibrationStatus();
    	setRawFrameFlagState(true);
    

        // Image-Capture
        /////////////////////////////////////////////////////////////////////////////////////////////////////
    	std::cout << "Press [Enter] to Capture 1 frame, or type 's' and press [Enter] to skip: ";
    	std::getline(std::cin, input); 
    	if (input.empty()) {
            int num_frames = 1;
            std::string input2;
    	    std::cout << "How many frames to capture?\n";
    	    std::getline(std::cin, input2); 
            num_frames = std::stoi(input2);
            if(num_frames < 0 || num_frames > 50) {
                std::cout << "INVALID NUMBER OF FRAMES. GO THINK ABOUT YOUR LIFE\n";
                num_frames = 1;
                std::cout << "ok. I'll give you one frame cuz i'm nice.\n";
            }
    	    std::cout << "Capturing " << std::to_string(num_frames) << " Frames\n";
            //NOW..... for some really complicated sequences of if-statements. There must be a better way of doing this but I've got tunnel-vision
            if(offsetCalibrationBuffered && flatCalibrationBuffered && alignmentCalibrationBuffered) {  // we just performed offset and flat and alignment, so we don't have to pass any existing filenames to frame-capture
                captureFrames(num_frames,true,"","","",true);
                // captureFrames(num_frames,false,"reducedoffsetcalibrationdata.file","reducedflatcalibrationdata.file","alignmentcalibrationdata.file",true);
            }
            else {      //TODO: Expand this to cover the cases where we have some calibrations buffered??? maybe? --it's gonna get messy
                if(samplingStatus == 0) {       //  Full-Size
                    captureFrames(num_frames,true,"offsetcalibrationdata.file","flatcalibrationdata.file","alignmentcalibrationdata.file",true);
                }
                else if(samplingStatus == 1) {  // Downsampled
                    captureFrames(num_frames,true,"reducedoffsetcalibrationdata.file","reducedflatcalibrationdata.file","reducedalignmentcalibrationdata.file",true);       //Set save individual frames to true
                    // captureFrames(num_frames,false,"reducedoffsetcalibrationdata.file","reducedflatcalibrationdata.file","reducedalignmentcalibrationdata.file",true);
                }
    	
            }
        } 
    	else if (input == "s" || input == "S") {
    		std::cout << "Skipping Frame Capture\n";
    		// Place your "skip" logic here
    	} 
    	else {
    		std::cout << "Invalid input. Proceeding by default.\n";
    	}
    }
    catch(const std::runtime_error &e){
        printf("error: %s\n",e.what());
    }
}

int main (void){
// SETUP
    if(!setCallback(callback)){
        printf("failed setting hardware callback\n");
    }
    else{
        printf("call back set successfully \n");
    }
    std::this_thread::sleep_for(std::chrono::seconds(5));

    waitTillConnected();
    printf("connected\n");
    printf("version data: %s\n",getVersions());
    printf("SDK version: %s\n",getSDKVersion());
    
    getCalibrationStatus();

    // set_xray_window(1000000000);
    set_xray_window(250000000);
    execute_sampling_toggle_test();

    std::this_thread::sleep_for(std::chrono::seconds(5));
    // while(true)
    //     std::this_thread::sleep_for(std::chrono::seconds(5));

    return 0;
}

void __stdcall callback(int op, int counter,void *userdata, int dsize){
    (void) counter;
    (void) userdata;
    (void) dsize;

    switch (op){
        case DE_HARD_AVERAGE:
            printf("Received hard de\n");
            if(samplingStatus == 0) {       //Adding handling for saving full-size and downsampled images
                if(!saveData((unsigned char *)userdata,dsize,"hardde_"+std::to_string(counter))) {
                    printf("failed to save hard de image");
                }
            }
            else if(samplingStatus == 1) {
                if(!saveData((unsigned char *)userdata,dsize,"smallhardde_"+std::to_string(counter))) {
                    printf("failed to save small hard de image");
                }
            }
            //timer.mark();
            break;

        case DE_SOFT_AVERAGE:
            printf("Received soft de\n");
            if(samplingStatus == 0) {       //Adding handling for saving full-size and downsampled images
                if(!saveData((unsigned char *)userdata,dsize,"softde_"+std::to_string(counter))) {
                    printf("failed to save soft de image");
                }
            }
            else if(samplingStatus == 1) {
                if(!saveData((unsigned char *)userdata,dsize,"smallsoftde_"+std::to_string(counter))) {
                    printf("failed to save small soft de image");
                }
            }
            //timer.mark();
            break;

        case DR_AVERAGE:
            printf("Received DR average\n");
            if(samplingStatus == 0) {       //Adding handling for saving full-size and downsampled images
                if(!saveData((unsigned char *)userdata,dsize,"drimage_"+std::to_string(counter))) {
                    printf("failed to save dr image");
                }
            }
            else if(samplingStatus == 1) {
                if(!saveData((unsigned char *)userdata,dsize,"smalldrimage_"+std::to_string(counter))) {
                    printf("failed to save small dr image");
                }
            }
            //timer.mark("Received DR image");
            //captureDone = true;
            break;

        case PREPROCESSED_ALIGNMENT:
            printf("Received PREPROCESSED ALIGNMENT\n");
            //timer.mark("received averaged pre-processed image");
            break;
        
        case PREPROCESSED_AVERAGE:
            printf("Received AVERAGE_PREPROCESSED\n");
            //timer.mark("received averaged pre-processed image");
            break;

        case PREPROCESSED_FRAME:
            printf("Received preprocessed frame %d size: %d\n",counter,dsize);
            //timer.mark("received prepeocessed image");
            break;

        case DR_FRAME:
            printf("Received dr frame %d size: %d\n",counter,dsize);
            if(samplingStatus == 0) {       //Adding handling for saving full-size and downsampled images
                if(!saveData((unsigned char *)userdata,dsize,"dr_frame_"+std::to_string(counter))) {
                    printf("failed to save dr frame\n");
                }
            }
            else if(samplingStatus == 1) {
                if(!saveData((unsigned char *)userdata,dsize,"reduced_dr_frame_"+std::to_string(counter))) {
                    printf("failed to save small dr frame\n");
                }
            }
            //timer.mark("received dr of pre processed image");
            break;

        case START_CAPTURE_ERROR:
            printf("Received START_CAPTURE_ERROR ");
            //timer.mark();
            break;

        case CAPTURE_CYCLE_ERROR:
            printf("capture error (%s)\n",(char *)userdata);
            //timer.mark();
            break;

        case DEBUG_PROCESSING_ERROR:
            printf("Received DEBUG_PROCESSING_ERROR ");
            //timer.mark();
            break;

        case XRAY_WINDOW_UPDATED:
            printf("xray window updated\n");
            windowUpdated = true;
            //timer.mark("xray window",false);
            break;

        case CAPTURE_CANCELLED:
            printf("Received CAPTURE_CANCELLED ");
            //timer.mark();
            captureCancelled = true;
            break;

        case FLAT_CALIBRATION_DATA:
            printf("Received FLAT_CALIBRATION_DATA size %d\n",dsize);
            if(samplingStatus == 0) {       //Adding handling for saving full-size and downsampled images
                if(!saveData((unsigned char *)userdata,dsize,"flatcalibrationdata.file")) {
                    printf("failed to save flat calibration data\n");
                }
            }
            else if(samplingStatus == 1) {
                if(!saveData((unsigned char *)userdata,dsize,"reducedflatcalibrationdata.file")) {
                    printf("failed to save small flat calibration data\n");
                }
            }
            //timer.mark();
            break;

        case OFFSET_CALIBRATION_DONE:
            printf("Received OFFSET_CALIBRATION_DONE\n");
            //timer.mark();
            break;

        case RAW_FRAME:
            printf("Received raw frame of size %d and counter %d\n",dsize,counter);
            //std::string raw_filename = "raw_frame_"+std::to_string(counter);
            if(samplingStatus == 0) {       //Adding handling for saving full-size and downsampled images
                if(!saveData((unsigned char *)userdata,dsize,"raw_frame_"+std::to_string(counter))) {
                    printf("failed to save raw frame\n");
                }
            }
            else if(samplingStatus == 1) {
                if(!saveData((unsigned char *)userdata,dsize,"reduced_raw_frame_"+std::to_string(counter))) {
                    printf("failed to save small raw frame\n");
                }
            }
			//timer.mark("frame delay",true);
			//captureDone = true;
            break;

        case USER_WARNING:
            printf("Received USER_WARNING ");
            //timer.mark();
            break;

        case ALIGNMENT_CALIBRATION_DATA:
            printf("Received ALIGNMENT_CALIBRATION_DATA size: %d\n",dsize);
            if(samplingStatus == 0) {       //Adding handling for saving full-size and downsampled images
                if(!saveData((unsigned char *)userdata,dsize,"alignmentcalibrationdata.file")) {
                    printf("failed to save alignment calibration data\n");
                }
            }
            else if(samplingStatus == 1) {
                if(!saveData((unsigned char *)userdata,dsize,"reducedalignmentcalibrationdata.file")) {
                    printf("failed to save small alignment calibration data\n");
                }
            }
            //timer.mark();
            break;

        case OFFSET_CALIBRATION_DATA:
            printf("Received OFFSET_CALIBRATION_DATA size: %d\n",dsize);
            if(samplingStatus == 0) {       //Adding handling for saving full-size and downsampled images
                if(!saveData((unsigned char *)userdata,dsize,"offsetcalibrationdata.file")) {
                    printf("failed to save offset calibration data\n");
                }
            }
            else if(samplingStatus == 1) {
                if(!saveData((unsigned char *)userdata,dsize,"reducedoffsetcalibrationdata.file")) {
                    printf("failed to save small offset calibration data\n");
                }
            }
            //timer.mark();
            break;

        case CAPTURE_OPERATION_ENDED:
            printf("capture operation ended\n");
            captureDone= true;
            //timer.mark("capture operation ended");
            break;

        case TRIGGER_PARAMETERS_SET_SUCCESSFUL:
            //printf("Received code for trigger params set successful ");
            //captureOperationDone = true;
            //timer.mark();
            break;

        case TRIGGER_PARAMETERS_SET_FAILED:
            printf("Received code for trigger parameters failed ");
            //captureOperationDone = true;
            //timer.mark();
            break;

        case POST_READOUT_START_MSEC:
            //printf("Received post readout delay %llu ",*((uint64_t *)userdata));
            //captureOperationDone = true;
            //timer.mark();
            break;

        case PRE_READOUT_END_MSEC:
            //printf("Received pre readout delay %llu ",*((uint64_t *)userdata));
            //captureOperationDone = true;
            //timer.mark();
            break;

        case CAPTURE_OPERATION_STARTED:
            printf("capture operation started\n");
            captureStarted = true;
            //timer.mark("capture started",false);
            break;

        case CANCEL_OPERATION_SUCCEEDED:
            printf("cancel operation succeeded\n");
            //captureCancelled = true;
            break;

        case CANCEL_OPERATION_FAILED:
            printf("cancel operation failed (%s)\n",(char *)userdata);
            //captureCancelled = true;
            break;

        case CALIBRATION_DR_IMAGE: {
            printf("received calibration dr %d image of size %d\n",counter,dsize);
            std::string cal_img_type = "";
            if(calibrtion_dr_image_id == 1) {
                cal_img_type = "offset";
            }
            else if(calibrtion_dr_image_id == 2) {
                cal_img_type = "flat";
            }
            else if(calibrtion_dr_image_id == 3) {
                cal_img_type = "alignment";
            }
            if(samplingStatus == 0) {       //Adding handling for saving full-size and downsampled images
                if(!saveData((unsigned char *)userdata,dsize,"calibration_dr_"+std::to_string(calibrtion_dr_image_id)+std::to_string(counter))) {
                    printf("failed to save calibration dr\n");
                }
            }
            else if(samplingStatus == 1) {
                if(!saveData((unsigned char *)userdata,dsize,"reduced_calibration_dr_"+std::to_string(calibrtion_dr_image_id)+std::to_string(counter))) {
                    printf("failed to save small calibration dr\n");
                }
            }
            break;
        }

        case DOWNSAMPLING_TOGGLED:
            printf("received opcode to indicate downsampling toggled\n");
            break;

        case DOWNSAMPLING_ENABLED:
            printf("received opcode to indicate downsampling has been enabled\n");
    	    samplingStatus = 1;
            samplingStatusReceived = true;
            break;

        case DOWNSAMPLING_DISABLED:
            printf("received an opcode to indicate that the downsampling has been disabled\n");
    	    samplingStatus = 0;
            samplingStatusReceived = true;
            break;

        default:
            printf("unsupported code %d, is the SDK up to date\n",op);
            break;
    }
    return;
}


//tail -F /run/media/mmcblk0p3/log/taurus.log | grep -E "first frame have been written to RAM:|starting capture state machine: first call"
