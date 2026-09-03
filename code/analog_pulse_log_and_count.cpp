/*      CHRIS MITCHELL    JULY 2026                                                                                 */
/*      PROGRAM FOR ALMOST REAL TIME SIGNAL ANALYSIS AT HIGH RECORDING FREQUENCY FOR DIGILENT USB OSCILLISCOPE      */
/*      USES WAVEFORMS SDK, CODE IS BASED ON SAMPLE                                                                 */
/*                                                                                                                  */
/*      This program records the signal for a given interval and then PAUSES to analyse the signal for pulses       */
/*      program will catalog pulses to a csv and can also record the signal to a csv.                               */
/*      Occasionally the program can run into some sort of buffer error, usually on closing the csv files...        */
/*      I did not have the time to find a solution.                                                                 */

#include "sample.h"
#include <time.h>
#include <iostream>
#include <fstream>
using namespace std; 

// prints info about time (timestamps) including time passed since parameter "time"
clock_t status(clock_t time, bool showTimePass) {
    clock_t t = clock();
    printf("Clocks: %ld\t", t);
    printf("Seconds: %f\t", double(t) / CLOCKS_PER_SEC);
    if (showTimePass) printf("Time Passed: %f", (double)(clock() - time) / CLOCKS_PER_SEC);
    printf("\n");
    return t;
}

//TODO: adding keyboard interrupt would be nice
int main(int carg, char **szarg) {

    //////////       DEFAULT SETTINGS        /////////////
    //////////////////////////////////////////////////////
    ///     1 for Sine Wave     2 for DC Signal     //////
    const int ANALOG_O_MODE = 2;
    //////////////////////////////////////////////////////
    int HZAQ = 50000;
    float MINUTES = 0.5;
    int SEC_PER_RECORDING = 5;
    double PULSE_THRESHOLD_ENTER = 0.04;
    double PULSE_THRESHOLD_EXIT = 0.03;
    int RECORDINGS_PER_FILE = 4;
    //////////////////////////////////////////////////////

    ///   SETTINGS FILE, FILE INPUT   ///
    ifstream settingsin("settings.txt");
    if (!settingsin.is_open()) {
        printf("no settings.txt found...creating file...\n");
        ofstream settingsout("settings.txt");
        if (!settingsout) {
            printf("Can't create new files\n");
            return 1;
        }
    // generate settings file //
        settingsout << "Settings, don't tamper with format or it will cause problems. Delete and run .exe to restore defaults\n";
        //settingsout << ANALOG_O_MODE << "\n";
        settingsout << "Sampling Frequency(Hz):" << HZAQ << "\n";
        settingsout << "Total minutes to record for(float):" << MINUTES << "\n";
        settingsout << "Seconds to record at a time:" << SEC_PER_RECORDING << "\n";
        settingsout << "Pulse detection threshold \"entrance\"(V):" << PULSE_THRESHOLD_ENTER << "\n";
        settingsout << "Pulse detection Threshold \"exit\"(V):" << PULSE_THRESHOLD_EXIT << "\n";
        settingsout << "\"Recordings\" per file (set to 0 to disable recording to file):" << RECORDINGS_PER_FILE << "\n";
        settingsout.close();
        return 0;
    }
    else {
        char line[255];
    // read settings file //
        settingsin.getline(line, sizeof(line), '\n');
        //settingsin.getline(line, sizeof(line),  ':');
        //settingsin >> ANALOG_O_MODE;
        settingsin.getline(line, sizeof(line), ':');
        settingsin >> HZAQ;
        settingsin.getline(line, sizeof(line), ':');
        settingsin >> MINUTES;
        settingsin.getline(line, sizeof(line), ':');
        settingsin >> SEC_PER_RECORDING;
        settingsin.getline(line, sizeof(line), ':');
        settingsin >> PULSE_THRESHOLD_ENTER;
        settingsin.getline(line, sizeof(line), ':');
        settingsin >> PULSE_THRESHOLD_EXIT;
        settingsin.getline(line, sizeof(line), ':');
        settingsin >> RECORDINGS_PER_FILE;
    // display settings to for confirmation //
        printf("Recording Settings:\nRecord Frequency:%d\tTotal Minutes:%f\tSec. Per:%d", HZAQ, MINUTES, SEC_PER_RECORDING);
        printf("\nPulse Threshold Entrance:%f\tPulse Threshold Exit:%f\n", PULSE_THRESHOLD_ENTER, PULSE_THRESHOLD_EXIT);
    }

    HDWF hdwf;
    STS sts;
    char szError[512] = {0};
    char filename[] = "record00.csv";
    const int NRECORDINGS = (int)((MINUTES * 60.0) / (float)SEC_PER_RECORDING);
    const int NSAMPLES_PER_RECORDING = HZAQ * SEC_PER_RECORDING;
    const int SAMPLES_PER_FILE = NSAMPLES_PER_RECORDING * RECORDINGS_PER_FILE;
    int cPulses = 0;
    double* rgdSamples = new double[NSAMPLES_PER_RECORDING];
    int cSamples = 0, tSamples = 0, cRecordings = 0;
    int cAvailable, cLost, cCorrupted;
    bool fLost = false, fCorrupted = false;

    ///   OPEN FIRST AVAILABLE DEVICE   ///
    if(!FDwfDeviceOpen(-1, &hdwf)) {
        FDwfGetLastErrorMsg(szError);
        printf("Device open failed\n\t%s", szError);
        return 0;
    }
    
    ///   ANALOG OUTPUT,    SIGNAL  GENERATION    ///
    const double AO_HZ = 10, AO_AMP = 1.41, AO_OFF = 5;
    if (ANALOG_O_MODE == 1) {
        printf("\nGenerating Sin Wave with freq.=%f amp.=%f off.=%f...\n", AO_HZ, AO_AMP, AO_OFF);
        FDwfAnalogOutNodeEnableSet(hdwf, 0, AnalogOutNodeCarrier, true);        // enable first channel
        FDwfAnalogOutNodeFunctionSet(hdwf, 0, AnalogOutNodeCarrier, funcSine);  // set sine function
        FDwfAnalogOutNodeFrequencySet(hdwf, 0, AnalogOutNodeCarrier, AO_HZ);    // set frequency
        FDwfAnalogOutNodeAmplitudeSet(hdwf, 0, AnalogOutNodeCarrier, AO_AMP);   // set amplitude, which is half of pk2pk
        FDwfAnalogOutNodeOffsetSet(hdwf, 0, AnalogOutNodeCarrier, AO_OFF);      // offset
        FDwfAnalogOutConfigure(hdwf, 0, true);                                  // start signal generation
    }
    else if (ANALOG_O_MODE == 2) {
        printf("\nGenerating DC SIGNAL off.=%f...\n", AO_OFF);
        FDwfAnalogOutNodeEnableSet(hdwf, 0, AnalogOutNodeCarrier, true);        // enable first channel
        FDwfAnalogOutNodeFunctionSet(hdwf, 0, AnalogOutNodeCarrier, funcDC);  // set sine function
       FDwfAnalogOutNodeOffsetSet(hdwf, 0, AnalogOutNodeCarrier, AO_OFF);       // offset
        FDwfAnalogOutConfigure(hdwf, 0, true);                                  // start signal generation
    }

    ///  ANALOG INPUT   ///
    FDwfAnalogInChannelEnableSet(hdwf, 0, true);            // enable first channel  
    //FDwfAnalogInChannelOffsetSet(hdwf, 0, -2);            // set  offset
    //FDwfAnalogInChannelRangeSet(hdwf, 0, 4);              // set  pk2pk input range
    FDwfAnalogInAcquisitionModeSet(hdwf, acqmodeRecord);    // Acquire mode: Record
    FDwfAnalogInFrequencySet(hdwf, HZAQ);                   // Record Frequency
    FDwfAnalogInRecordLengthSet(hdwf, SEC_PER_RECORDING);   // Sets the Record length in seconds.
    Wait(2); //wait atleast 2 seconds for stabilisation or something like that

    ///   START FILE OUTPUT   ///
    ofstream loggerout;
    ofstream pulsedataout;
    if(SAMPLES_PER_FILE > 0) loggerout.open(filename);
    pulsedataout.open("pulses.csv");
    pulsedataout << "number, max, samplenumber\n";
    if (!loggerout || !pulsedataout) {
        printf("Can't create new files\n");
        return 1;
    }

    ///   TIME,  BENCHMARK   ///
    clock_t begin = clock();
    printf("\nSTART\n"); 
    clock_t time = status(begin, false);

    ///     RECORDING, WRITING, PULSE IDENTIFICATION    ///
    while (cRecordings < NRECORDINGS) {

        ///     OPEN NEW FILE   ///
        if (SAMPLES_PER_FILE > 0 && tSamples % SAMPLES_PER_FILE == 0) {
            if ((filename[7] - 48) == 9) {
                if ((filename[6] - 48) == 9) filename[6] = 48;
                else filename[6]++;
                filename[7] = 48;
            }
            else filename[7]++;
            loggerout.close();
            loggerout.open(filename);
            printf("opening new file %s\n", filename);
        }
        /////....

        ///     RECORD DATA     ///
        printf("\nStart Recording...\n");
        FDwfAnalogInConfigure(hdwf, false, true);
        cSamples = 0;
        while (cSamples < NSAMPLES_PER_RECORDING) {
            if (!FDwfAnalogInStatus(hdwf, true, &sts)) { //there's a problem, stop everything
                printf("error");
                delete[] rgdSamples; // clean up
                loggerout.close();
                pulsedataout.close();
                FDwfDeviceCloseAll(); // close all opened devices
                return 0;
            }
            if (cSamples == 0 && (sts == stsCfg || sts == stsPrefill || sts == stsArm)) {
                // Acquisition not yet started.
                continue;
            }

            // retrieve available samples, check for corrupt/missing //
            FDwfAnalogInStatusRecord(hdwf, &cAvailable, &cLost, &cCorrupted);
            cSamples += cLost;
            if (cLost) fLost = true;
            if (cCorrupted) fCorrupted = false;
            if (!cAvailable) break;

            // copy samples from device //
            FDwfAnalogInStatusData(hdwf, 0, &rgdSamples[cSamples], cAvailable);
            cSamples += cAvailable;
        }

        ///     STOP RECORDING      ///
        FDwfAnalogInConfigure(hdwf, false, false);
        printf("Recording Stopped...\n");
        tSamples += cSamples;
        cRecordings++;

        ///     FILES MISSING, CORRUPTED    ///
        if (fLost || cCorrupted) {
            if (fLost) printf("Device reports missing samples...you should \"Reduce frequency\"\n");
            else printf("Device reports corrupted samples...you should \"Reduce frequency\"\n");
            printf("Stopping...\n");
            delete[] rgdSamples; // clean up
            loggerout.close();
            pulsedataout.close();
            FDwfDeviceCloseAll(); // close all opened devices
            return 0;
        }

        ///     PROCESS RECORDED DATA   ///
        time = status(time, true);
        bool inPulse = false;
        double* sample = nullptr;
        double max = PULSE_THRESHOLD_ENTER;
        int maxsample = 0;
        int count = 0;
        printf("Processing Data...\n");        
        for (int i = 0; i < NSAMPLES_PER_RECORDING; i++) {
            sample = &rgdSamples[i];
        // pulse identification //
            if (!inPulse and *sample > PULSE_THRESHOLD_ENTER) inPulse = true;
            if (inPulse) {
                if (*sample <= PULSE_THRESHOLD_EXIT) {
                    inPulse = false;
                    cPulses++; count++;
        // copy pulse info to dedicated csv //
                    pulsedataout << cPulses << "," << max << "," << maxsample << "\n";
                    max = PULSE_THRESHOLD_ENTER;
                }
                else if (*sample > max) {
                    max = *sample;
                    maxsample = tSamples + i - NSAMPLES_PER_RECORDING;
                }
            }
        // copy sample to csv //
            if(SAMPLES_PER_FILE > 0) loggerout << *sample << "\n";
        }
        if (count != 0) printf("%d pulses\n", count);
        time = status(time, true);
    }

    ///     TIME, BENCHMARK     ///
    clock_t end = clock();
    printf("\nEND\n\nTOTAL TIME:%f seconds\n", (double)(end - begin) / CLOCKS_PER_SEC);
    printf("Pulses Counted:%d\n", cPulses);

    ///   CLEAN UP   ///
    delete[] rgdSamples;
    loggerout.close();
    pulsedataout.close();
    FDwfDeviceCloseAll(); // close all opened devices
    return 0;
}
