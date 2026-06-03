#pragma once

#include <string>
#include <cstdint>

#ifdef __cplusplus
extern "C" {
#endif

#ifdef windows
  #define DLL_EXPORT __declspec(dllexport)
#else
  #define DLL_EXPORT
#endif

#ifndef windows
 #define __stdcall
#endif

/*operation codes*/
#define DE_HARD_AVERAGE 1
#define DE_SOFT_AVERAGE 2
#define DR_AVERAGE 3
#define PREPROCESSED_AVERAGE 4

#define PREPROCESSED_ALIGNMENT 5
#define PREPROCESSED_FRAME 6
#define DR_FRAME 7
#define RAW_FRAME 10

#define START_CAPTURE_ERROR 11
#define CAPTURE_CYCLE_ERROR 12
#define DEBUG_PROCESSING_ERROR 13
#define XRAY_WINDOW_UPDATED 14
#define XRAY_WINDOW_ERROR 15
#define CAPTURE_CANCELLED 16
#define FLAT_CALIBRATION_DATA 17
#define OFFSET_CALIBRATION_DONE 18
#define TRIGGER_PARAMETERS_SET_SUCCESSFUL 19
#define TRIGGER_PARAMETERS_SET_FAILED 20

#define USER_WARNING 21
#define ALIGNMENT_CALIBRATION_DATA 22
#define OFFSET_CALIBRATION_DATA 23

#define POST_READOUT_START_MSEC 24
#define PRE_READOUT_END_MSEC 25

#define CAPTURE_OPERATION_ENDED 26
#define CAPTURE_OPERATION_STARTED 27

#define CANCEL_OPERATION_SUCCEEDED 28
#define CANCEL_OPERATION_FAILED 29

#define CALIBRATION_DR_IMAGE 30

#define DOWNSAMPLING_TOGGLED 31
#define DOWNSAMPLING_ENABLED 32
#define DOWNSAMPLING_DISABLED 33

//Callback function
typedef void(__stdcall *hardwareCallBack)(int op, int counter,void *userData, int dSize);
extern hardwareCallBack callBack;

/*
Function that accepts callback pointer
takes in pointer to hardware call back function
this function also establishes connection with the hardware
*/
DLL_EXPORT bool setCallback(hardwareCallBack cb);

//Calibration Functions, will respond with callbacks
/*
Function to offset calibrate the panel
takes in number of frames to use for offset calibration
also path variable specifies folder in which data will be accumilated
both args are mandatory
saveRaw - save raw data
path - path for saving data
*/
DLL_EXPORT bool offsetCalibrate(int nFrames, bool saveIndividualFrames);

/*
Function to return the status of current offset calibration
true - offset calibrated
false - offset not calibrated
*/
DLL_EXPORT bool offsetCalibrateStatus(void);

/*
Function to return the status of current flat calibration
true - flat calibrated
false - flat not calibrated
*/
DLL_EXPORT bool flatCalibrateStatus(void);

/*
Function to flat calibrate the panel
takes in number of frames to use for offset calibration
also path variable specifies folder in which data will be accumilated
both args are mandatory
kvp, mas and sid source settings
saveRaw - save raw data
*/
DLL_EXPORT bool flatCalibrate(int nFrames, bool saveIndividualFrames, const char *offsetFile);

/*
Function to return the status of current alignment calibration
true - alignment calibrated
false - no alignment calibration exist
*/
DLL_EXPORT bool alignmentCalibrationStatus(void);

/*
Function to generate aligbnment calibration for the panel
saveRaw - save raw data
captures 1 frame with alignment object in place
*/
DLL_EXPORT bool alignmentCalibrate(bool saveIndividualFrames, const char *offsetFile, const char *flatFile);

//Capture Functions, will respond with callbacks
/*
function starts ct scan
takes in number of projections, frames per projection, rotation per projection
CURRENTLY NOT BEING USED
*/
DLL_EXPORT bool startCT(int projections, int framesPerProjection,float rotationPerProjection,std::string path);

/*
function to capture n frames
captures requested number of nFrames
computes pre-processed images from raw frames
generates de and dr of the averaged ppl data

saveRaw - true: saves encrypted individual pre-processed frames to disk
          false: saves the final encrypted averaged frame, its DR and DE variations
path - workspace for operations

flatFile - if provided, this file will be used for gain correcting raw data.
           if left empty, user should calibrate the panel before starting real captures.
*/
DLL_EXPORT bool captureFrames(int nFrames, bool saveIndividialFrames,const char *offsetFile, const char *flatFile, const char *alignmentFile,bool computeDe);

/*
function that sets integration time
takes in an unsigned integer, window is in nano seconds scale
*/
DLL_EXPORT bool setIntegrationTime(uint64_t window);

//Misc functions
/*
Reads integration time, this is a cached value.
Integration time is read from  the harware just after connection and also when the user 
changes it through setIntegrationTime()

This returns cached value, if a user reads this value immediatly after calling 
setIntegrationTime(), they might get back cached value.

This value is eventually updated when the panel responds back to the SDK after completing
the operation.
*/
DLL_EXPORT uint64_t requestIntegrationTime(void);

/*
This also returns cached value, it is requested at the time of connection
returns version data of embedded components via a string, ui can display this string
in a text box somewhere.
*/
DLL_EXPORT const char * getVersions(void);

/*
 * Function returns sensor data
 * */
DLL_EXPORT const char * getSensorData(void);

/*
 * Function that fetches capture status
 */
DLL_EXPORT const char * getCaptureStatus(void);

/*
 * Function that fetches connection status with the hardware
 * returns true if connected
 *         false if no connection
 */
DLL_EXPORT bool getConnectionStatus(void);

/*
 * Function that fetches the current dll version
 */
 DLL_EXPORT const char * getSDKVersion(void);

 /*
 * Function to update firmware
 */
DLL_EXPORT bool updateFirmware(std::string firmwareUpdateFile);

/*
 * compute DE offline
 */
DLL_EXPORT bool computeDE(const char *preProcessedFrame,const char * alignmentFile, int arbOffset, double attcmpHard, double harcmpHard, double subadjHard, double attcmpSoft, double harcmpSoft, double subadjSoft);

/*
 * updates the default de coefficients used during live de correction
 */
DLL_EXPORT bool setDeCoefficients(double attcmpHard, double harcmpHard, double subadjHard, double attcmpSoft, double harcmpSoft, double subadjSoft);

/*
 * Function to set hardware trigger parameters
 * trigDelayMsec - delay from the start of integration after which hardware trigger will appear in msec
 * trigAssertTimeMsec - width of the trigger pulse in msec
 * Please note these are rounded off by the hardware to the nearest row time
 */
DLL_EXPORT bool setHardwareTriggerParameters(uint64_t postReadoutDelay, uint64_t preReadoutDelay);

/*
 * Function to get hardware trigger parameters
 * This function triggers 2 callbacks with
 * TRIG_DELAY and TRIG_ASSERT
 * interpret the buffer as 64 bit unsigned integer
 */
DLL_EXPORT bool getHardwareTriggerParameters(void);

/*
 * Cancels running capture instance
 */
DLL_EXPORT bool cancelCapture(void);

/*
 * controls the flag that sends out raw data
 * state
 *      true - sdk sends out raw frame
 *      false - sdk will not send out raw frames
 *  raw frames will be encrypted
 */
DLL_EXPORT void setRawFrameFlagState(bool state);

/*
 * gets the stte of raw frames flag
 * if true - sdk sends out raw frames
 * if false - sdk will not send out raw frames
 */
DLL_EXPORT bool getRawFrameFlagState(void);

/*
 * updates the default de coefficients used during live de correction
 */
DLL_EXPORT bool setDeCoefficients(double attcmpHard, double harcmpHard, double subadjHard, double attcmpSoft, double harcmpSoft, double subadjSoft);

/*
 * This function will toggle downsampling in the embedded
 * based on the current down sampling state,
 * if enabled downsampling is disabled and if disabled
 * down sampling is enabled
 *
 * down sampled image is 640 X 768 pixels per layer
 */
DLL_EXPORT bool toggleFrameDownsampling(void);

/*
 * This function will get the status of downsampling
 * this triggers sdk to send 2 opcodes
 * DOWNSAMPLING_ENABLED - if downsampling is enabled and
 * DOWNSAMPLING_DISABLED - if downsampling is disabled
 */
DLL_EXPORT bool getDownsamplingStatus(void);

#ifdef __cplusplus
}
#endif
