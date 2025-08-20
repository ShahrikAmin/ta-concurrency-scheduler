#ifndef INTERRUPTS_H
#define INTERRUPTS_H

#include <fstream>
#include <string>

// Global variable declaration
extern int runningTime;

// Global array declaration (vector table)
extern int vectorTable[];

// Function declarations
void loadExternalFiles(const std::string &filename);
void saveSystemStatus(int time, const std::string &filename, bool append);
std::string readTraceFile(const std::string &filename, std::ofstream &outFile, int currentPID);
std::string simulateFork(std::ifstream &file, std::ofstream &outFile, int currentPID);
std::string simulateExec(std::ifstream &file, std::ofstream &outFile, int currentPID);
std::string executeStandardInterruptProcedure(std::ifstream &file, bool isSyscall, std::ofstream &outFile);

#endif // INTERRUPTS_H
