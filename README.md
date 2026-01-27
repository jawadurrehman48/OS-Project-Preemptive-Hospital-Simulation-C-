# 🏥 Preemptive Hospital Simulation System (C++)

A multi-threaded hospital management simulation developed as an **Operating Systems course project**.  
This project focuses on **core OS concepts and system-level functionality** rather than advanced UI or graphics.

The simulation models how an operating system schedules tasks, handles limited resources, and manages **preemptive execution** in real-time scenarios.

---



<p align="center">
  <img src="img.png" alt="Hospital Simulation Dashboard" width="800">
</p>

A multi-threaded hospital management simulation developed as an Operating Systems project...


## 👥 Team Members
- Jawad Ur Rehman  
- Roohen  
- Awais  

---

## 📌 Project Overview

This system simulates a hospital environment where:
- Multiple doctors work in parallel (threads)
- Patients arrive with different priorities
- Emergency patients can **preempt** ongoing treatments
- Resources like beds and operating rooms are limited

The goal is to demonstrate how real operating systems handle:
- Concurrency  
- Scheduling  
- Resource allocation  
- Deadlock prevention  
- Process interruption and resumption  

---

## ⚙️ Key Features

### 1. Multithreading
Each doctor runs as a separate thread using:
cpp
std::thread

## 2. Priority Scheduling

Patients are stored in a **priority queue**:

- Priority `1` → Emergency (VIP)  
- Priority `10` → Normal patients  

Higher priority patients are always served first.

---

## 3. Preemptive Execution

If an emergency patient arrives:

- A normal patient's treatment is interrupted  
- Progress is saved  
- Emergency patient is treated first  
- Normal patient resumes later  

This mimics **preemptive process scheduling in OS**.

---

## 4. Resource Management

The system manages limited resources:

- Beds  
- Operating Rooms (OR)  

Doctors must acquire resources before starting a task:

cpp
requestResources()
releaseResources()

## 5. Deadlock Prevention

If resources are not available:

- The system blocks execution  
- Increments deadlock prevention counter  
- Waits until resources are free  

---

## 6. Process State Saving

When preempted:

- Patient progress is saved  
- Task resumes from the same point later  

This simulates **context switching**.

---

## 7. Logging System

The system generates:

- Global logs → `hospital_log.txt`  
- Individual patient logs → `patient_<id>.txt`  

Logs include:

- Arrival  
- Task start  
- Preemption  
- Discharge  

---

## 🖥️ User Interface

The project uses a **simple console-based UI (Windows only)**.  
The UI is intentionally minimal — the focus is on **functionality and system logic**, not graphics.

The dashboard displays:

- Doctor status  
- Resource usage  
- Priority queue  
- System logs  
- Performance metrics  

---

## 🎮 Controls

| Key | Action |
|-----|--------|
| 1   | Add normal patient |
| 2   | Add emergency patient (preempt) |
| 3   | Add batch of patients |
| ESC | Exit simulation |

---

## 🧠 OS Concepts Demonstrated

- Multithreading  
- Mutex locks  
- Condition variables  
- Priority scheduling  
- Preemption  
- Deadlock handling  
- Resource allocation  
- Context switching  
- Real-time simulation  

---

## 🛠️ Technologies Used

- Language: **C++**
- Libraries:
  - `<thread>`
  - `<mutex>`
  - `<condition_variable>`
  - `<queue>`
  - `<windows.h>`

---

## 🚀 How to Run

> This project is designed for **Windows** (uses `windows.h` and `conio.h`).

### Compile:
```bash
g++ main.cpp -o hospital -std=c++11

