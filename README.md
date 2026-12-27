# Preemptive Hospital Simulation

A multi-threaded hospital simulation in C++ that demonstrates how an operating system schedules work, shares limited resources and handles interruptions. Built as an Operating Systems course project.

<p align="center">
  <img src="img.png" alt="Hospital simulation dashboard" width="800">
</p>

## How it works

Doctors act like CPU cores and patients act like processes.

- **5 doctors** work in parallel, each on its own thread.
- **Patients** wait in a priority queue. Emergency patients (priority 1) go before normal patients (priority 10).
- **Preemption:** an emergency can interrupt a normal patient's treatment. Progress is saved and the treatment resumes later.
- **Shared resources:** 15 beds and 3 operating rooms. A doctor must get the resources a task needs before starting it.
- **Deadlock prevention:** if the resources aren't free, the doctor waits, and the event is counted on the dashboard.

## Operating system concepts

| Concept | In the simulation |
|---|---|
| Multithreading | One `std::thread` per doctor |
| Synchronization | Mutexes and condition variables |
| Priority scheduling | Priority queue of patients |
| Preemption and context switching | Interrupted treatment is saved and resumed |
| Resource allocation | Beds and operating rooms |

## Run it

The project uses `windows.h` and `conio.h`, so it needs **Windows** and a C++ compiler such as MinGW-w64.

```bash
git clone https://github.com/jawadurrehman48/OS-Project-Preemptive-Hospital-Simulation-C-.git
cd OS-Project-Preemptive-Hospital-Simulation-C-
g++ main.cpp -o hospital -std=c++14
hospital.exe
```

## Controls

| Key | Action |
|---|---|
| `1` | Add a normal patient |
| `2` | Add an emergency patient |
| `3` | Add a batch of 5 patients |
| `Esc` | Exit |

## Logs

The program writes `hospital_log.txt` for all events and one `patient_<id>.txt` file for each patient, covering arrival, treatment, preemption and discharge.

## Team

- [Jawad Ur Rehman](https://github.com/jawadurrehman48)
- Roohen
- Awais
