#include <iostream>
#include <fstream>
#include <string>
#include <iomanip>   // For std::hex and std::setw
#include <algorithm> // For std::remove and std::sort
#include <cstdlib>   // For rand() and srand()
#include <stdexcept> // For std::invalid_argument and std::out_of_range
#include <vector>
#include <ctime>   // For time()
#include <queue>   // Foor std::queue
#include <sstream> // For std::stringstream
#include <cstdint> // For UINT32_MAX

const std::string STUDENT1 = "101155583"; // shahrik student numbe
const std::string STUDENT2 = "101276841"; // timur student number

enum ProcessState
{
    NEW,
    READY,
    RUNNING,
    WAITING,
    TERMINATED
};

enum EventType
{
    PROCESS_ARRIVAL,
    CPU_BURST_COMPLETE,
    IO_COMPLETE,
    TIMEOUT
};

struct MemoryPartition
{
    unsigned int partitionNumber;
    unsigned int size;
    int occupiedByPID; // as per assignment -1 if free, else store the PID #
};

struct PCB
{
    int pid;
    unsigned int memorySize;   // in MB
    unsigned int arrivalTime;  // in ms
    unsigned int totalCPUTime; // in ms
    unsigned int ioFrequency;  // in ms
    unsigned int ioDuration;   // in ms
    int priority;              // Priority level (higher number = higher priority)
    ProcessState state;
    unsigned int remainingCPUTime; // in ms
    int partitionNumber;           // Assigned partition number (-1 if not allocated)
};

// Structure for Events
struct Event
{
    unsigned int timestamp;
    EventType type;
    PCB *process;
    unsigned long long sequence; // To maintain insertion order
    unsigned int burstTime;      // New field to track burst time
};

// Comparator for Event Priority Queue (Min-Heap based on timestamp and sequence)
struct CompareEvent
{
    bool operator()(const Event &a, const Event &b) const
    {
        if (a.timestamp != b.timestamp)
            return a.timestamp > b.timestamp; // Earlier timestamp has higher priority
        return a.sequence > b.sequence;       // Earlier sequence has higher priority
    }
};

// Comparator for Priority Queue (Max-Heap based on priority)
struct ComparePriority
{
    bool operator()(const PCB *a, const PCB *b) const
    {
        if (a->priority != b->priority)
            return a->priority < b->priority;   // Higher priority comes first
        return a->arrivalTime > b->arrivalTime; // Earlier arrival time comes first if priorities are equal
    }
};

// Global Variables
std::vector<MemoryPartition> memoryPartitions = {
    {1, 40, -1},
    {2, 25, -1},
    {3, 15, -1},
    {4, 10, -1},
    {5, 8, -1},
    {6, 2, -1}};
std::vector<PCB> processList;                                                       // All processes
std::priority_queue<Event, std::vector<Event>, CompareEvent> eventQueue;            // Event Queue
std::queue<PCB *> readyQueueFCFS;                                                   // FCFS Ready Queue (FIFO)
std::priority_queue<PCB *, std::vector<PCB *>, ComparePriority> readyQueuePriority; // Priority Ready Queue (Max-Heap)
std::queue<PCB *> readyQueueRoundRobin;                                             // Round Robin Ready Queue (FIFO)
std::queue<PCB *> waitingForMemoryQueue;                                            // Queue for processes waiting for memory
unsigned int currentTime = 0;                                                       // Simulation time in ms
PCB *runningProcess = nullptr;
unsigned long long globalSequence = 0; // Global sequence number for events

// Function Prototypes
std::vector<PCB> readInputData(const std::string &inputFile);
int allocateMemoryBestFit(PCB &process);
void deallocateMemory(int pid);
unsigned int getProcessMemorySize(int pid);
std::string getStateName(ProcessState state);
unsigned int calculateTotalMemory();
unsigned int calculateFragmentation();
void logExecutionHeader(std::ofstream &execFile);
void logExecution(int time, int pid, const std::string &oldState, const std::string &newState, std::ofstream &execFile);
void logMemoryStatusHeader(std::ofstream &memFile);
void logMemoryStatus(int time, std::ofstream &memFile);
void attemptMemoryAllocationFCFS(std::ofstream &execFile, std::ofstream &memFile);
void scheduleNextProcessFCFS(std::ofstream &execFile, std::ofstream &memFile);
void runFCFSScheduler(std::ofstream &execFile, std::ofstream &memFile);
void attemptMemoryAllocationPriority(std::ofstream &execFile, std::ofstream &memFile);
void scheduleNextProcessPriority(std::ofstream &execFile, std::ofstream &memFile);
void runPriorityScheduler(std::ofstream &execFile, std::ofstream &memFile);
void attemptMemoryAllocationRoundRobin(std::ofstream &execFile, std::ofstream &memFile);
void scheduleNextProcessRoundRobin(std::ofstream &execFile, std::ofstream &memFile);
void runRoundRobinScheduler(std::ofstream &execFile, std::ofstream &memFile);

// Function to calculate total memory dynamically
unsigned int calculateTotalMemory()
{
    unsigned int total = 0;
    for (const auto &partition : memoryPartitions)
    {
        total += partition.size;
    }
    return total;
}

// Function to calculate internal fragmentation
unsigned int calculateFragmentation()
{
    unsigned int fragmentation = 0;
    for (const auto &partition : memoryPartitions)
    {
        if (partition.occupiedByPID != -1)
        {
            unsigned int proc_size = getProcessMemorySize(partition.occupiedByPID);
            fragmentation += (partition.size - proc_size);
        }
    }
    return fragmentation;
}

// Function to read input data from file
std::vector<PCB> readInputData(const std::string &filename)
{
    std::vector<PCB> processes;
    std::ifstream infile(filename);
    std::string line;

    while (std::getline(infile, line))
    {
        if (line.empty())
            continue;
        std::stringstream ss(line);
        PCB process;
        char comma;

        ss >> process.pid >> comma >> process.memorySize >> comma >> process.arrivalTime >> comma >> process.totalCPUTime >> comma >> process.ioFrequency >> comma >> process.ioDuration >> comma >> process.priority;

        process.state = NEW;
        process.remainingCPUTime = process.totalCPUTime;
        process.partitionNumber = -1;

        processes.push_back(process);
    }

    return processes;
}

// Function to get memory size of a process by PID
unsigned int getProcessMemorySize(int pid)
{
    for (const auto &process : processList)
    {
        if (process.pid == pid)
        {
            return process.memorySize;
        }
    }
    return 0; // Not found
}

// Best-Fit Memory Allocation
int allocateMemoryBestFit(PCB &process)
{
    int bestFitPartition = -1;
    unsigned int minSize = UINT32_MAX;

    for (auto &partition : memoryPartitions)
    {
        if (partition.occupiedByPID == -1 && partition.size >= process.memorySize)
        {
            if (partition.size < minSize)
            {
                minSize = partition.size;
                bestFitPartition = partition.partitionNumber;
            }
        }
    }

    if (bestFitPartition != -1)
    {
        for (auto &partition : memoryPartitions)
        {
            if (partition.partitionNumber == bestFitPartition)
            {
                partition.occupiedByPID = process.pid;
                process.partitionNumber = partition.partitionNumber;
                break;
            }
        }
    }

    return bestFitPartition;
}

// Deallocate memory when a process terminates
void deallocateMemory(int pid)
{
    for (auto &partition : memoryPartitions)
    {
        if (partition.occupiedByPID == pid)
        {
            partition.occupiedByPID = -1;
            break;
        }
    }
}

// Function to get state name as string
std::string getStateName(ProcessState state)
{
    switch (state)
    {
    case NEW:
        return "NEW";
    case READY:
        return "READY";
    case RUNNING:
        return "RUNNING";
    case WAITING:
        return "WAITING";
    case TERMINATED:
        return "TERMINATED";
    default:
        return "UNKNOWN";
    }
}
void logExecutionHeader(std::ofstream &execFile)
{
    execFile << "+------------------------------------------------+\n";
    execFile << "|Time of Transition |PID | Old State | New State |\n";
    execFile << "+------------------------------------------------+\n";
}

void logExecution(int time, int pid, const std::string &oldState, const std::string &newState, std::ofstream &execFile)
{
    execFile << "| " << std::setw(16) << time << " | "
             << std::setw(3) << pid << " | "
             << std::setw(9) << oldState << " | "
             << std::setw(10) << newState << " |\n";
}

void logMemoryStatusHeader(std::ofstream &memFile)
{
    memFile << "+------------------------------------------------------------------------------------------+\n";
    memFile << "|Time of Event |Memory Used | Partitions State |Total Free Memory |Usable Free Memory |\n";
    memFile << "+------------------------------------------------------------------------------------------+\n";
}

void logMemoryStatus(int time, std::ofstream &memFile)
{
    unsigned int memoryUsed = 0;
    std::string partitionsState;
    unsigned int totalMemory = 0;
    unsigned int fragmentation = calculateFragmentation();

    for (const auto &partition : memoryPartitions)
    {
        partitionsState += std::to_string(partition.occupiedByPID) + ",";
        if (partition.occupiedByPID != -1)
        {
            memoryUsed += partition.size; // Assuming exact fit
        }
        totalMemory += partition.size;
    }

    // Remove trailing comma
    if (!partitionsState.empty())
        partitionsState.pop_back();

    unsigned int totalFree = totalMemory - memoryUsed;
    unsigned int usableFree = (totalFree > fragmentation) ? (totalFree - fragmentation) : 0;

    memFile << "| " << std::setw(12) << time << " | "
            << std::setw(11) << memoryUsed << " | "
            << std::setw(22) << partitionsState << " | "
            << std::setw(17) << totalFree << " | "
            << std::setw(19) << usableFree << " |\n";
}

// FCFS scheduler  without Preemption
void attemptMemoryAllocationFCFS(std::ofstream &execFile, std::ofstream &memFile)
{
    std::queue<PCB *> tempQueue;
    bool memoryChanged = false;

    while (!waitingForMemoryQueue.empty())
    {
        PCB *process = waitingForMemoryQueue.front();
        waitingForMemoryQueue.pop();
        int partition = allocateMemoryBestFit(*process);
        if (partition != -1)
        {
            // Log NEW to READY transition
            logExecution(currentTime, process->pid, "NEW", "READY", execFile);
            process->state = READY;
            readyQueueFCFS.push(process);
            memoryChanged = true;
        }
        else
        {
            tempQueue.push(process); // Still waiting
        }
    }

    waitingForMemoryQueue = tempQueue;

    if (memoryChanged)
    {
        // Log memory status after allocations
        logMemoryStatus(currentTime, memFile);
    }
}

// Function to schedule the next process from the FCFS ready queue
void scheduleNextProcessFCFS(std::ofstream &execFile, std::ofstream &memFile)
{
    if (runningProcess == nullptr && !readyQueueFCFS.empty())
    {
        runningProcess = readyQueueFCFS.front();
        readyQueueFCFS.pop();
        // Log READY to RUNNING transition
        logExecution(currentTime, runningProcess->pid, "READY", "RUNNING", execFile);
        runningProcess->state = RUNNING;

        // Determine burst time
        unsigned int burstTime = runningProcess->ioFrequency;
        if (burstTime > runningProcess->remainingCPUTime)
        {
            burstTime = runningProcess->remainingCPUTime;
        }

        // Schedule CPU Burst Completion event
        Event cpuBurstEvent = {currentTime + burstTime, CPU_BURST_COMPLETE, runningProcess, globalSequence++, burstTime};
        eventQueue.push(cpuBurstEvent);
    }
}

// FCFS Scheduler Implementation without Preemption
void runFCFSScheduler(std::ofstream &execFile, std::ofstream &memFile)
{
    // Initialize Arrival Events
    for (auto &process : processList)
    {
        Event arrivalEvent = {process.arrivalTime, PROCESS_ARRIVAL, &process, globalSequence++, 0};
        eventQueue.push(arrivalEvent);
    }

    // Log initial memory status
    logMemoryStatusHeader(memFile);
    logMemoryStatus(currentTime, memFile);

    // Write headers for execution file
    logExecutionHeader(execFile);

    while (!eventQueue.empty() || runningProcess != nullptr || !readyQueueFCFS.empty() || !waitingForMemoryQueue.empty())
    {
        if (eventQueue.empty())
        {
            if (runningProcess != nullptr)
            {
                // Running process will finish via events
                break;
            }
            else if (!readyQueueFCFS.empty())
            {
                // Schedule the next process
                scheduleNextProcessFCFS(execFile, memFile);
                continue;
            }
            else if (!waitingForMemoryQueue.empty())
            {
                // Attempt to allocate memory for waiting processes
                attemptMemoryAllocationFCFS(execFile, memFile);
                continue;
            }
            else
            {
                break; // Simulation complete
            }
        }

        // Get the next event timestamp
        unsigned int nextTime = eventQueue.top().timestamp;
        currentTime = nextTime;

        // Collect all events at currentTime
        std::vector<Event> currentEvents;
        while (!eventQueue.empty() && eventQueue.top().timestamp == nextTime)
        {
            currentEvents.push_back(eventQueue.top());
            eventQueue.pop();
        }

        // Process all currentEvents in the order they were added
        for (const auto &event : currentEvents)
        {
            PCB *process = event.process;

            switch (event.type)
            {
            case PROCESS_ARRIVAL:
                // Handle process arrival
                if (process->state == NEW)
                {
                    // Attempt to allocate memory
                    int partition = allocateMemoryBestFit(*process);
                    if (partition != -1)
                    {
                        // Log NEW to READY transition
                        logExecution(currentTime, process->pid, "NEW", "READY", execFile);
                        process->state = READY;
                        readyQueueFCFS.push(process);
                        // Log memory status
                        logMemoryStatus(currentTime, memFile);
                    }
                    else
                    {
                        // Add to waiting queue for memory
                        waitingForMemoryQueue.push(process);
                    }
                }
                break;

            case CPU_BURST_COMPLETE:
                if (process->state == RUNNING)
                {
                    // Check if process will terminate or perform I/O
                    if (process->remainingCPUTime <= process->ioFrequency)
                    {
                        // Process will terminate
                        process->state = TERMINATED;
                        logExecution(currentTime, process->pid, "RUNNING", "TERMINATED", execFile);
                        deallocateMemory(process->pid);
                        // Log memory status
                        logMemoryStatus(currentTime, memFile);
                        runningProcess = nullptr;
                    }
                    else
                    {
                        // Process will perform I/O
                        process->remainingCPUTime -= process->ioFrequency;
                        process->state = WAITING;
                        logExecution(currentTime, process->pid, "RUNNING", "WAITING", execFile);
                        // Schedule I/O Completion
                        Event ioCompleteEvent = {currentTime + process->ioDuration, IO_COMPLETE, process, globalSequence++, 0};
                        eventQueue.push(ioCompleteEvent);
                        runningProcess = nullptr;
                    }
                }
                break;

            case IO_COMPLETE:
                if (process->state == WAITING)
                {
                    // I/O completed, transition to READY
                    process->state = READY;
                    logExecution(currentTime, process->pid, "WAITING", "READY", execFile);
                    readyQueueFCFS.push(process);
                    // No memory change, so no need to log memory status
                }
                break;

            default:
                // Unknown event type
                break;
            }
        }

        // After processing all events at currentTime, attempt memory allocation for waiting processes
        attemptMemoryAllocationFCFS(execFile, memFile);

        // Schedule the next process if CPU is free
        scheduleNextProcessFCFS(execFile, memFile);
    }

    // After all events, log termination if any process is still running
    if (runningProcess != nullptr && runningProcess->state != TERMINATED)
    {
        unsigned int terminationTime = currentTime + runningProcess->remainingCPUTime;
        currentTime = terminationTime;
        logExecution(currentTime, runningProcess->pid, "RUNNING", "TERMINATED", execFile);
        deallocateMemory(runningProcess->pid);
        logMemoryStatus(currentTime, memFile);
        runningProcess = nullptr;
    }
}

// Priority Scheduler Implementation without Preemption

// Function to attempt memory allocation for waiting processes (Priority)
void attemptMemoryAllocationPriority(std::ofstream &execFile, std::ofstream &memFile)
{
    std::queue<PCB *> tempQueue;
    bool memoryChanged = false;

    while (!waitingForMemoryQueue.empty())
    {
        PCB *process = waitingForMemoryQueue.front();
        waitingForMemoryQueue.pop();
        int partition = allocateMemoryBestFit(*process);
        if (partition != -1)
        {
            // Log NEW to READY transition
            logExecution(currentTime, process->pid, "NEW", "READY", execFile);
            process->state = READY;
            readyQueuePriority.push(process);
            memoryChanged = true;
        }
        else
        {
            tempQueue.push(process); // Still waiting
        }
    }

    waitingForMemoryQueue = tempQueue;

    if (memoryChanged)
    {
        // Log memory status after allocations
        logMemoryStatus(currentTime, memFile);
    }
}

// Function to schedule the next process from the Priority ready queue
void scheduleNextProcessPriority(std::ofstream &execFile, std::ofstream &memFile)
{
    if (runningProcess == nullptr && !readyQueuePriority.empty())
    {
        runningProcess = readyQueuePriority.top();
        readyQueuePriority.pop();
        // Log READY to RUNNING transition
        logExecution(currentTime, runningProcess->pid, "READY", "RUNNING", execFile);
        runningProcess->state = RUNNING;

        // Determine burst time
        unsigned int burstTime = runningProcess->ioFrequency;
        if (burstTime > runningProcess->remainingCPUTime)
        {
            burstTime = runningProcess->remainingCPUTime;
        }

        // Schedule CPU Burst Completion event
        Event cpuBurstEvent = {currentTime + burstTime, CPU_BURST_COMPLETE, runningProcess, globalSequence++, burstTime};
        eventQueue.push(cpuBurstEvent);
    }
}

// Priority Scheduler Implementation without Preemption
void runPriorityScheduler(std::ofstream &execFile, std::ofstream &memFile)
{
    // Initialize Arrival Events
    for (auto &process : processList)
    {
        Event arrivalEvent = {process.arrivalTime, PROCESS_ARRIVAL, &process, globalSequence++, 0};
        eventQueue.push(arrivalEvent);
    }

    // Log initial memory status
    logMemoryStatusHeader(memFile);
    logMemoryStatus(currentTime, memFile);

    // Write headers for execution file
    logExecutionHeader(execFile);

    while (!eventQueue.empty() || runningProcess != nullptr || !readyQueuePriority.empty() || !waitingForMemoryQueue.empty())
    {
        if (eventQueue.empty())
        {
            if (runningProcess != nullptr)
            {
                // Running process will finish via events
                break;
            }
            else if (!readyQueuePriority.empty())
            {
                // Schedule the next process
                scheduleNextProcessPriority(execFile, memFile);
                continue;
            }
            else if (!waitingForMemoryQueue.empty())
            {
                // Attempt to allocate memory for waiting processes
                attemptMemoryAllocationPriority(execFile, memFile);
                continue;
            }
            else
            {
                break; // Simulation complete
            }
        }

        // Get the next event timestamp
        unsigned int nextTime = eventQueue.top().timestamp;
        currentTime = nextTime;

        // Collect all events at currentTime
        std::vector<Event> currentEvents;
        while (!eventQueue.empty() && eventQueue.top().timestamp == nextTime)
        {
            currentEvents.push_back(eventQueue.top());
            eventQueue.pop();
        }

        // Process all currentEvents in the order they were added
        for (const auto &event : currentEvents)
        {
            PCB *process = event.process;

            switch (event.type)
            {
            case PROCESS_ARRIVAL:
                // Handle process arrival
                if (process->state == NEW)
                {
                    // Attempt to allocate memory
                    int partition = allocateMemoryBestFit(*process);
                    if (partition != -1)
                    {
                        // Log NEW to READY transition
                        logExecution(currentTime, process->pid, "NEW", "READY", execFile);
                        process->state = READY;
                        readyQueuePriority.push(process);
                        // Log memory status
                        logMemoryStatus(currentTime, memFile);
                    }
                    else
                    {
                        // Add to waiting queue for memory
                        waitingForMemoryQueue.push(process);
                    }
                }
                break;

            case CPU_BURST_COMPLETE:
                if (process->state == RUNNING)
                {
                    // Check if process will terminate or perform I/O
                    if (process->remainingCPUTime <= process->ioFrequency)
                    {
                        // Process will terminate
                        process->state = TERMINATED;
                        logExecution(currentTime, process->pid, "RUNNING", "TERMINATED", execFile);
                        deallocateMemory(process->pid);
                        // Log memory status
                        logMemoryStatus(currentTime, memFile);
                        runningProcess = nullptr;
                    }
                    else
                    {
                        // Process will perform I/O
                        process->remainingCPUTime -= process->ioFrequency;
                        process->state = WAITING;
                        logExecution(currentTime, process->pid, "RUNNING", "WAITING", execFile);
                        // Schedule I/O Completion
                        Event ioCompleteEvent = {currentTime + process->ioDuration, IO_COMPLETE, process, globalSequence++, 0};
                        eventQueue.push(ioCompleteEvent);
                        runningProcess = nullptr;
                    }
                }
                break;

            case IO_COMPLETE:
                if (process->state == WAITING)
                {
                    // I/O completed, transition to READY
                    process->state = READY;
                    logExecution(currentTime, process->pid, "WAITING", "READY", execFile);
                    readyQueuePriority.push(process);
                    // No memory change, so no need to log memory status
                }
                break;

            default:
                // Unknown event type
                break;
            }
        }

        // After processing all events at currentTime, attempt memory allocation for waiting processes
        attemptMemoryAllocationPriority(execFile, memFile);

        // Schedule the next process if CPU is free
        scheduleNextProcessPriority(execFile, memFile);
    }

    // After all events, log termination if any process is still running
    if (runningProcess != nullptr && runningProcess->state != TERMINATED)
    {
        unsigned int terminationTime = currentTime + runningProcess->remainingCPUTime;
        currentTime = terminationTime;
        logExecution(currentTime, runningProcess->pid, "RUNNING", "TERMINATED", execFile);
        deallocateMemory(runningProcess->pid);
        logMemoryStatus(currentTime, memFile);
        runningProcess = nullptr;
    }
}

// Round Robin Scheduler Implementation with Preemption

// Function to attempt memory allocation for waiting processes (Round Robin)
void attemptMemoryAllocationRoundRobin(std::ofstream &execFile, std::ofstream &memFile)
{
    std::queue<PCB *> tempQueue;
    bool memoryChanged = false;

    while (!waitingForMemoryQueue.empty())
    {
        PCB *process = waitingForMemoryQueue.front();
        waitingForMemoryQueue.pop();
        int partition = allocateMemoryBestFit(*process);
        if (partition != -1)
        {
            // Log NEW to READY transition
            logExecution(currentTime, process->pid, "NEW", "READY", execFile);
            process->state = READY;
            readyQueueRoundRobin.push(process);
            memoryChanged = true;
        }
        else
        {
            tempQueue.push(process); // Still waiting
        }
    }

    waitingForMemoryQueue = tempQueue;

    if (memoryChanged)
    {
        // Log memory status after allocations
        logMemoryStatus(currentTime, memFile);
    }
}

// Function to schedule the next process from the Round Robin ready queue
void scheduleNextProcessRoundRobin(std::ofstream &execFile, std::ofstream &memFile)
{
    if (runningProcess == nullptr && !readyQueueRoundRobin.empty())
    {
        runningProcess = readyQueueRoundRobin.front();
        readyQueueRoundRobin.pop();
        // Log READY to RUNNING transition
        logExecution(currentTime, runningProcess->pid, "READY", "RUNNING", execFile);
        runningProcess->state = RUNNING;

        // Determine burst time: min(quantum, remainingCPUTime, ioFrequency)
        unsigned int quantum = 100; // 100 ms time quantum
        unsigned int burstTime = std::min(quantum, runningProcess->remainingCPUTime);

        // If process needs to perform I/O within this burst
        if (runningProcess->ioFrequency > 0 && runningProcess->ioFrequency < burstTime)
        {
            burstTime = runningProcess->ioFrequency;
        }

        // Schedule CPU Burst Completion event
        Event cpuBurstEvent = {currentTime + burstTime, CPU_BURST_COMPLETE, runningProcess, globalSequence++, burstTime};
        eventQueue.push(cpuBurstEvent);

        // Schedule TIMEOUT event if burstTime equals quantum and process still has remaining CPU time
        if (burstTime == quantum && runningProcess->remainingCPUTime > burstTime)
        {
            Event timeoutEvent = {currentTime + burstTime, TIMEOUT, runningProcess, globalSequence++, burstTime};
            eventQueue.push(timeoutEvent);
        }
    }
}

// Round Robin Scheduler Implementation with Preemption
void runRoundRobinScheduler(std::ofstream &execFile, std::ofstream &memFile)
{
    // Initialize Arrival Events
    for (auto &process : processList)
    {
        Event arrivalEvent = {process.arrivalTime, PROCESS_ARRIVAL, &process, globalSequence++, 0};
        eventQueue.push(arrivalEvent);
    }

    // Log initial memory status
    logMemoryStatusHeader(memFile);
    logMemoryStatus(currentTime, memFile);

    // Write headers for execution file
    logExecutionHeader(execFile);

    while (!eventQueue.empty() || runningProcess != nullptr || !readyQueueRoundRobin.empty() || !waitingForMemoryQueue.empty())
    {
        if (eventQueue.empty())
        {
            if (runningProcess != nullptr)
            {
                // Running process will finish via events
                break;
            }
            else if (!readyQueueRoundRobin.empty())
            {
                // Schedule the next process
                scheduleNextProcessRoundRobin(execFile, memFile);
                continue;
            }
            else if (!waitingForMemoryQueue.empty())
            {
                // Attempt to allocate memory for waiting processes
                attemptMemoryAllocationRoundRobin(execFile, memFile);
                continue;
            }
            else
            {
                break; // Simulation complete
            }
        }

        // Get the next event timestamp
        unsigned int nextTime = eventQueue.top().timestamp;
        currentTime = nextTime;

        // Collect all events at currentTime
        std::vector<Event> currentEvents;
        while (!eventQueue.empty() && eventQueue.top().timestamp == nextTime)
        {
            currentEvents.push_back(eventQueue.top());
            eventQueue.pop();
        }

        // Process all currentEvents in the order they were added
        for (const auto &event : currentEvents)
        {
            PCB *process = event.process;

            switch (event.type)
            {
            case PROCESS_ARRIVAL:
                // Handle process arrival
                if (process->state == NEW)
                {
                    // Attempt to allocate memory
                    int partition = allocateMemoryBestFit(*process);
                    if (partition != -1)
                    {
                        // Log NEW to READY transition
                        logExecution(currentTime, process->pid, "NEW", "READY", execFile);
                        process->state = READY;
                        readyQueueRoundRobin.push(process);
                        // Log memory status
                        logMemoryStatus(currentTime, memFile);
                    }
                    else
                    {
                        // Add to waiting queue for memory
                        waitingForMemoryQueue.push(process);
                    }
                }
                break;

            case CPU_BURST_COMPLETE:
                if (process->state == RUNNING)
                {
                    // Subtract the burst time from remainingCPUTime
                    process->remainingCPUTime -= event.burstTime;

                    if (process->remainingCPUTime <= 0)
                    {
                        // Process has completed its CPU burst
                        process->state = TERMINATED;
                        logExecution(currentTime, process->pid, "RUNNING", "TERMINATED", execFile);
                        deallocateMemory(process->pid);
                        // Log memory status
                        logMemoryStatus(currentTime, memFile);
                        runningProcess = nullptr;
                    }
                    else
                    {
                        // Check if process needs to perform I/O
                        if (process->ioFrequency > 0 && process->remainingCPUTime >= process->ioFrequency)
                        {
                            // Process will perform I/O
                            process->state = WAITING;
                            logExecution(currentTime, process->pid, "RUNNING", "WAITING", execFile);
                            // Schedule I/O Completion
                            Event ioCompleteEvent = {currentTime + process->ioDuration, IO_COMPLETE, process, globalSequence++, 0};
                            eventQueue.push(ioCompleteEvent);
                            runningProcess = nullptr;
                        }
                        else
                        {
                            // Process will be preempted due to quantum timeout
                            process->state = READY;
                            logExecution(currentTime, process->pid, "RUNNING", "READY", execFile);
                            readyQueueRoundRobin.push(process);
                            runningProcess = nullptr;
                        }
                    }
                }
                break;

            case IO_COMPLETE:
                if (process->state == WAITING)
                {
                    // I/O completed, transition to READY
                    process->state = READY;
                    logExecution(currentTime, process->pid, "WAITING", "READY", execFile);
                    readyQueueRoundRobin.push(process);
                    // No memory change, so no need to log memory status
                }
                break;

            case TIMEOUT:
                if (process->state == RUNNING)
                {
                    // Quantum expired, preempt the process
                    // Subtract the burst time from remainingCPUTime
                    process->remainingCPUTime -= event.burstTime;

                    if (process->remainingCPUTime <= 0)
                    {
                        // Process has completed its CPU burst
                        process->state = TERMINATED;
                        logExecution(currentTime, process->pid, "RUNNING", "TERMINATED", execFile);
                        deallocateMemory(process->pid);
                        // Log memory status
                        logMemoryStatus(currentTime, memFile);
                        runningProcess = nullptr;
                    }
                    else
                    {
                        // Preempt the process
                        process->state = READY;
                        logExecution(currentTime, process->pid, "RUNNING", "READY", execFile);
                        readyQueueRoundRobin.push(process);
                        runningProcess = nullptr;
                    }
                }
                break;

            default:
                // Unknown event type
                break;
            }
        }

        // After processing all events at currentTime, attempt memory allocation for waiting processes
        attemptMemoryAllocationRoundRobin(execFile, memFile);

        // Schedule the next process if CPU is free
        scheduleNextProcessRoundRobin(execFile, memFile);
    }

    // After all events, log termination if any process is still running
    if (runningProcess != nullptr && runningProcess->state != TERMINATED)
    {
        unsigned int terminationTime = currentTime + runningProcess->remainingCPUTime;
        currentTime = terminationTime;
        logExecution(currentTime, runningProcess->pid, "RUNNING", "TERMINATED", execFile);
        deallocateMemory(runningProcess->pid);
        logMemoryStatus(currentTime, memFile);
        runningProcess = nullptr;
    }
}

int main(int argc, char *argv[])
{
    try
    {
        // Check for input file and scheduler type arguments
        if (argc < 3)
        {
            throw std::runtime_error("Usage: ./scheduler_simulator <scheduler_type> input_data_<student#1>_<student#2>.txt\n"
                                     "Scheduler types: fcfs, priority, roundrobin");
        }

        std::string schedulerType = argv[1];
        std::string inputFile = argv[2];

        // Validate scheduler type
        if (schedulerType != "fcfs" && schedulerType != "priority" && schedulerType != "roundrobin")
        {
            throw std::runtime_error("Invalid scheduler type. Use 'fcfs', 'priority', or 'roundrobin'.");
        }

        // Read input data
        processList = readInputData(inputFile);

        // Construct output file names based on scheduler type
        std::string execFileName = "execution_" + STUDENT1 + "_" + STUDENT2 + ".txt";
        std::string memFileName = "memory_status_" + STUDENT1 + "_" + STUDENT2 + ".txt";

        // Open output files
        std::ofstream execFile(execFileName);
        if (!execFile.is_open())
        {
            throw std::runtime_error("Error: Could not open execution output file.");
        }

        std::ofstream memFile(memFileName);
        if (!memFile.is_open())
        {
            throw std::runtime_error("Error: Could not open memory status output file.");
        }

        // Run the selected scheduler
        if (schedulerType == "fcfs")
        {
            runFCFSScheduler(execFile, memFile);
        }
        else if (schedulerType == "priority")
        {
            runPriorityScheduler(execFile, memFile);
        }
        else if (schedulerType == "roundrobin")
        {
            runRoundRobinScheduler(execFile, memFile);
        }

        // Close output files
        execFile.close();
        memFile.close();

        std::cout << "Scheduler Simulation (" << schedulerType << ") completed successfully. Check output files for results.\n";
    }
    catch (const std::exception &e)
    {
        std::cerr << "Error: " << e.what() << std::endl;
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
