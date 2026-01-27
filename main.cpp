#include <iostream>
#include <vector>
#include <string>
#include <queue>
#include <deque>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <fstream>
#include <chrono>
#include <iomanip>
#include <random>
#include <windows.h> 
#include <conio.h>

using namespace std;

// ==========================================
// 1. CONFIGURATION
// ==========================================
const int NUM_DOCTORS = 5;
const int TOTAL_BEDS = 15;
const int TOTAL_ORS = 3;

// Shared Resources
int availableBeds = TOTAL_BEDS;
int availableORs = TOTAL_ORS;

// Metrics
int deadlocksPrevented = 0;
int patientsTreated = 0;
double totalWaitTime = 0;
long long totalBusyTime = 0; 
clock_t simStartTime;

// Logs
deque<string> allLogs;
mutex logMtx;

// ==========================================
// 2. LOGGING ENGINE
// ==========================================
void logSystem(string msg) {
    lock_guard<mutex> lk(logMtx);
    time_t now = time(0);
    tm* ltm = localtime(&now);
    char buffer[80];
    strftime(buffer, 80, "[%H:%M:%S] ", ltm);
    string entry = string(buffer) + msg;
    
    allLogs.push_back(entry);
    if(allLogs.size() > 15) allLogs.pop_front(); 
    
    ofstream file("hospital_log.txt", ios::app);
    file << entry << endl;
}

void logPatientFile(int id, string name, string msg) {
    ofstream file("patient_" + to_string(id) + ".txt", ios::app);
    file << msg << endl;
}

// ==========================================
// 3. VISUAL ENGINE
// ==========================================
class UI {
    HANDLE hOut;
public:
    UI() {
        hOut = GetStdHandle(STD_OUTPUT_HANDLE);
        CONSOLE_CURSOR_INFO cInfo;
        GetConsoleCursorInfo(hOut, &cInfo);
        cInfo.bVisible = false;
        SetConsoleCursorInfo(hOut, &cInfo);
    }
    void color(int c) { SetConsoleTextAttribute(hOut, c); }
    void gotoXY(int x, int y) { SetConsoleCursorPosition(hOut, {(SHORT)x, (SHORT)y}); }
    
    void drawProgressBar(int x, int y, int val, int max, string label, int c) {
        gotoXY(x, y); color(7); cout << label << ": ";
        float p = (float)val / max;
        int fill = (int)(p * 20);
        color(8); cout << "["; color(c);
        for(int i=0; i<fill; i++) cout << "\xDB";
        color(8);
        for(int i=fill; i<20; i++) cout << "\xB0";
        color(8); cout << "] "; color(15); cout << val << "/" << max << " ";
    }
};
UI ui;

// ==========================================
// 4. DATA STRUCTURES
// ==========================================
enum TaskType { CHECKUP, LAB, SURGERY };

struct Patient {
    int id;
    string name;
    int priority; 
    clock_t arrivalTime;
    
    vector<TaskType> taskList; 
    int currentTaskIdx;
    int savedProgress; // Saved state if stopped
    bool isPreempted;
    
    Patient(string n, int p) 
        : name(n), priority(p), currentTaskIdx(0), savedProgress(0), isPreempted(false) {
        id = rand() % 9000 + 1000;
        arrivalTime = clock();
        
        // Assign Real Tasks
        taskList.push_back(CHECKUP); 
        if(rand()%2 == 0) taskList.push_back(LAB); 
        if(p == 1 || rand()%4 == 0) taskList.push_back(SURGERY); 
        
        logPatientFile(id, name, "--- ARRIVED ---");
    }
};

struct ComparePatient {
    bool operator()(Patient* a, Patient* b) { 
        // Priority 1 (Emergency) > Priority 10
        // If same priority, prioritize the one who was preempted (resuming)
        if(a->priority == b->priority) return !a->isPreempted;
        return a->priority > b->priority; 
    }
};

priority_queue<Patient*, vector<Patient*>, ComparePatient> waitingQueue;
mutex queueMtx;
condition_variable cv_scheduler;

struct Doctor {
    int id;
    string status;
    string currentPatient;
    int progress;
    bool preemptSignal; // SIGNAL TO STOP
};
Doctor doctors[NUM_DOCTORS];
mutex docMtx;

// ==========================================
// 5. RESOURCE & PREEMPTION LOGIC
// ==========================================
mutex resMtx;

bool requestResources(TaskType task) {
    lock_guard<mutex> lk(resMtx);
    int bed = 1; 
    int OR = (task == SURGERY) ? 1 : 0;
    
    if(availableBeds >= bed && availableORs >= OR) {
        availableBeds -= bed;
        availableORs -= OR;
        return true;
    }
    deadlocksPrevented++;
    return false;
}

void releaseResources(TaskType task) {
    lock_guard<mutex> lk(resMtx);
    availableBeds++;
    if(task == SURGERY) availableORs++;
}

void checkPreemption() {
    lock_guard<mutex> lk(docMtx);
    // Find a doctor treating a NORMAL patient to kick
    for(int i=0; i<NUM_DOCTORS; i++) {
        if(doctors[i].status != "IDLE" && doctors[i].currentPatient.find("EMERGENCY") == string::npos) {
            doctors[i].preemptSignal = true; // TRIGGER THE STOP
            logSystem("INTERRUPT SIGNAL sent to Dr " + to_string(i+1));
            return; // Only kick one
        }
    }
}

// ==========================================
// 6. DOCTOR THREAD (THE FIXED LOGIC)
// ==========================================
void doctorThread(int id) {
    { lock_guard<mutex> lk(docMtx); doctors[id] = {id, "IDLE", "---", 0, false}; }

    while(true) {
        Patient* p = nullptr;
        {
            unique_lock<mutex> lk(queueMtx);
            cv_scheduler.wait(lk, []{ return !waitingQueue.empty(); });
            p = waitingQueue.top();
            
            // Resource Check
            TaskType nextTask = p->taskList[p->currentTaskIdx];
            if(requestResources(nextTask)) {
                waitingQueue.pop();
            } else {
                lk.unlock();
                this_thread::sleep_for(chrono::milliseconds(200));
                continue;
            }
        }

        // Metrics
        if(!p->isPreempted) totalWaitTime += (double)(clock() - p->arrivalTime) / CLOCKS_PER_SEC;

        // Reset Signal
        { lock_guard<mutex> lk(docMtx); doctors[id].preemptSignal = false; }

        bool wasInterrupted = false;

        // --- TASK LOOP ---
        while(p->currentTaskIdx < p->taskList.size()) {
            TaskType task = p->taskList[p->currentTaskIdx];
            string taskName = (task==SURGERY)?"SURGERY":(task==LAB)?"LAB TEST":"CHECKUP";
            
            // LONGER DURATIONS (Real Seconds * 10 ticks)
            // Checkup = 50 ticks (5s), Lab = 80 ticks (8s), Surgery = 150 ticks (15s)
            int totalTicks = (task==SURGERY)?150:(task==LAB)?80:50;
            
            // Adjust for resumed progress
            int startTick = p->savedProgress; 
            p->savedProgress = 0; // Reset after loading

            // Log Start
            logSystem("Dr " + to_string(id+1) + " started " + taskName + " on " + p->name);
            logPatientFile(p->id, p->name, "Started " + taskName);

            // Update GUI
            {
                lock_guard<mutex> lk(docMtx);
                doctors[id].status = taskName;
                doctors[id].currentPatient = p->name;
            }

            // --- EXECUTION LOOP (Simulating Time) ---
            for(int i=startTick; i<=totalTicks; i++) {
                
                // 1. CHECK FOR EMERGENCY PREEMPTION
                {
                    lock_guard<mutex> lk(docMtx);
                    // If Signal received AND current patient is NOT Emergency
                    if(doctors[id].preemptSignal && p->priority != 1) {
                        wasInterrupted = true;
                        p->savedProgress = i; // Save where we stopped
                        goto StopWork; // BREAK OUT INSTANTLY
                    }
                    doctors[id].progress = (i * 100) / totalTicks;
                }
                
                // 2. Wait 100ms (Total time = ticks * 100ms)
                this_thread::sleep_for(chrono::milliseconds(100)); 
                totalBusyTime += 100;
            }

            // Task Done: Release and Move Next
            releaseResources(task);
            p->currentTaskIdx++;
            
            // If Next Task Exists, Need Resources Again
            if(p->currentTaskIdx < p->taskList.size()) {
                TaskType next = p->taskList[p->currentTaskIdx];
                // Try to get next resource. If fail, hold and wait (or release all - simpler here to wait)
                while(!requestResources(next)) {
                     logSystem("Dr " + to_string(id+1) + " waiting for resources...");
                     this_thread::sleep_for(chrono::seconds(1));
                }
            }
        }

        StopWork:; 

        if (wasInterrupted) {
            // PREEMPTION HANDLER
            logSystem("Dr " + to_string(id+1) + " PREEMPTED! Swapping...");
            
            // Release whatever resource we were holding
            releaseResources(p->taskList[p->currentTaskIdx]);
            
            // Visual Indication
            { lock_guard<mutex> lk(docMtx); doctors[id].status = "PREEMPTED"; }
            this_thread::sleep_for(chrono::seconds(1)); // Show user the stop
            
            p->isPreempted = true;
            // Push back to queue
            { lock_guard<mutex> lk(queueMtx); waitingQueue.push(p); }
            
            // Reset Doctor
            { lock_guard<mutex> lk(docMtx); doctors[id] = {id, "IDLE", "---", 0, false}; }
            
        } else {
            // DISCHARGE HANDLER
            patientsTreated++;
            {
                lock_guard<mutex> lk(docMtx);
                doctors[id].status = "IDLE";
                doctors[id].currentPatient = "---";
                doctors[id].progress = 0;
            }
            logSystem(p->name + " Discharged.");
            delete p;
        }
    }
}

// ==========================================
// 7. GUI RENDERER
// ==========================================
void renderDashboard() {
    ui.gotoXY(0, 0); ui.color(112); 
    cout << "   MediOS: PREEMPTIVE HOSPITAL SIMULATION                                         ";
    ui.color(7);

    // Metrics
    double elapsed = (double)(clock() - simStartTime) / CLOCKS_PER_SEC;
    double avgWait = (patientsTreated > 0) ? (totalWaitTime / patientsTreated) : 0.0;
    
    ui.gotoXY(2, 2); ui.color(15); cout << "METRICS";
    ui.gotoXY(2, 3); ui.color(8); cout << "-------";
    ui.gotoXY(2, 4); cout << "Avg Wait: "; ui.color(14); cout << fixed << setprecision(2) << avgWait << "s";
    ui.gotoXY(2, 5); ui.color(7); cout << "Deadlocks: "; ui.color(12); cout << deadlocksPrevented;

    // Resources
    {
        lock_guard<mutex> lk(resMtx);
        ui.drawProgressBar(35, 4, availableBeds, TOTAL_BEDS, "BEDS", 10);
        ui.drawProgressBar(35, 5, availableORs, TOTAL_ORS,   "ORs ", 11);
    }

    // Doctors
    ui.gotoXY(2, 9); ui.color(15); cout << "MEDICAL STAFF";
    ui.gotoXY(2, 10); ui.color(8); cout << "ID   STATUS       PATIENT         PROGRESS";
    ui.gotoXY(2, 11); cout << "-----------------------------------------------";

    {
        lock_guard<mutex> lk(docMtx);
        for(int i=0; i<NUM_DOCTORS; i++) {
            ui.gotoXY(2, 12+i);
            ui.color(15); cout << "#" << i+1 << "  ";
            
            int c = 10; // Green
            if(doctors[i].status == "SURGERY") c = 13; // Magenta
            if(doctors[i].status == "PREEMPTED") c = 14; // Yellow
            if(doctors[i].status == "IDLE") c = 8; // Grey
            if(doctors[i].currentPatient.find("VIP") != string::npos) c = 12; // Red
            
            ui.color(c);
            cout << left << setw(12) << doctors[i].status;
            ui.color(7); cout << setw(16) << doctors[i].currentPatient;
            
            ui.color(8); cout << "["; ui.color(c);
            int b = doctors[i].progress/10;
            for(int k=0; k<10; k++) cout << (k<b?"\xDB":"\xB0");
            ui.color(8); cout << "]";
        }
    }

    // Queue
    ui.gotoXY(2, 19); ui.color(15); cout << "PRIORITY QUEUE";
    ui.gotoXY(2, 20); ui.color(8); cout << "------------------------------------------------------------";
    ui.gotoXY(2, 21);
    {
        lock_guard<mutex> lk(queueMtx);
        if(waitingQueue.empty()) { cout << "[ Empty ]"; }
        else {
            auto temp = waitingQueue;
            int count=0;
            while(!temp.empty() && count++ < 3) {
                Patient* p = temp.top(); temp.pop();
                ui.color(p->priority==1?12:10); cout << "[" << p->name << "] ";
            }
            if(!temp.empty()) { ui.color(8); cout << "..."; }
        }
    }

    // Logs
    ui.gotoXY(2, 24); ui.color(15); cout << "LOGS";
    ui.gotoXY(2, 25); ui.color(8); cout << "------------------------------------------------------------";
    {
        lock_guard<mutex> lk(logMtx);
        int y=26;
        int count=0;
        for(auto it = allLogs.rbegin(); it != allLogs.rend(); ++it) {
            if(count++ > 3) break;
            ui.gotoXY(2, y++); ui.color(7); cout << left << setw(60) << *it;
        }
    }
    
    ui.gotoXY(0, 31); ui.color(112); 
    cout << " [1] Add Normal (Long Task)  [2] EMERGENCY (PREEMPT!)  [3] Batch  [ESC] Exit  ";
    ui.color(0);
}

// ==========================================
// 8. MAIN
// ==========================================
int main() {
    remove("hospital_log.txt");
    simStartTime = clock();

    vector<thread> pool;
    for(int i=0; i<NUM_DOCTORS; i++) {
        pool.push_back(thread(doctorThread, i));
        pool.back().detach();
    }

    int pCount = 1;
    bool running = true;

    while(running) {
        renderDashboard();
        
        if(_kbhit()) {
            char k = _getch();
            if(k == '1') {
                // NORMAL PATIENT
                Patient* p = new Patient("Norm-" + to_string(pCount++), 10);
                { lock_guard<mutex> lk(queueMtx); waitingQueue.push(p); }
                cv_scheduler.notify_one();
            }
            else if(k == '2') {
                // EMERGENCY PATIENT
                Patient* p = new Patient("VIP-" + to_string(pCount++), 1);
                
                // 1. Add to Queue
                { lock_guard<mutex> lk(queueMtx); waitingQueue.push(p); }
                
                // 2. Trigger Preemption
                checkPreemption();
                
                // 3. Notify threads
                cv_scheduler.notify_all();
                
                logSystem("!!! EMERGENCY TRIGGERED !!!");
            }
            else if(k == '3') {
                for(int i=0; i<5; i++) {
                    Patient* p = new Patient("Batch-" + to_string(pCount++), 10);
                    { lock_guard<mutex> lk(queueMtx); waitingQueue.push(p); }
                }
                cv_scheduler.notify_all();
            }
            else if(k == 27) running = false;
        }
        Sleep(100);
    }
    return 0;
}