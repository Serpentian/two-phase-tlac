# Two-Phase Commit (2PC) in C

This project is a **C implementation of the Two-Phase Commit (2PC) protocol**,

It implements:

* A **Transaction Manager (TM)**
* Multiple **Resource Managers (RM)**
* A **central message-passing server**
* FIFO or unordered message delivery
* Timeout-based abort logic

---

# Overview

## Architecture

The system consists of three main components:

### 1. Server

The server:

* Accepts TCP connections
* Stores messages in a `MessageBucket`
* Routes messages to recipients on request
* Supports:

  * FIFO delivery
  * Unordered (random) delivery

Each client connection runs in its own thread.

---

### 2. Transaction Manager (TM)

The Transaction Manager:

1. Waits for all RMs to send `Prepared`
2. If all are prepared → sends `Commit`
3. If timeout expires → sends `Abort`

It maintains:

* A set of managed RMs
* A set of prepared RMs
* Timeout logic

---

### 3. Resource Manager (RM)

Each Resource Manager:

1. Simulates work
2. Sends `Prepared` to TM
3. Waits for:

   * `Commit`
   * `Abort`
   * Or timeout

If timeout expires → aborts locally.

---

# Protocol

Messages are serialized as:

```
from;to;content;clock
```

Example:

```
rm1;tm1;Prepared;0
```

Network protocol between client and server:

* Send message:

  ```
  s:<serialized_message>
  ```
* Receive message:

  ```
  r:<recipient_name>
  ```
* Close connection:

  ```
  bye
  ```

---

# Project Structure

```
src/
 ├── client.c
 ├── server.c
 ├── network_manager.c
 ├── message.c
 ├── message_box.c
 ├── message_bucket.c
 ├── transaction_manager.c
 ├── resource_manager.c
 └── ...
CMakeLists.txt
```

Core modules:

| Module                | Purpose                       |
| --------------------- | ----------------------------- |
| `server.c`            | TCP message router            |
| `client.c`            | Entry point for TM or RM      |
| `network_manager`     | Send/receive abstraction      |
| `message`             | Serialization/parsing         |
| `message_box`         | FIFO / unordered queues       |
| `message_bucket`      | Per-recipient message storage |
| `transaction_manager` | 2PC coordinator               |
| `resource_manager`    | 2PC participant               |

---

# Build Instructions

## Requirements

* Linux or macOS
* CMake ≥ 3.16
* POSIX-compatible system
* pthread support

## Build

```bash
cmake -S . -B build
cmake --build build -j
```

Or clean rebuild:

```bash
rm -rf build
cmake -S . -B build
cmake --build build -j
```

---

# Running the System

## 1. Start the Server

FIFO delivery (default):

```bash
./build/lbee_server 9999
```

Unordered delivery:

```bash
./build/lbee_server 9999 unordered
```

---

## 2. Start Transaction Manager

Example with 3 resource managers:

```bash
./build/lbee_client localhost 9999 tm tm1 rm1 rm2 rm3 100
```

Arguments:

```
hostname
port
type = tm
tmName
rmName1 rmName2 ... rmNameN
initDuration(ms)
```

---

## 3. Start Resource Managers

Example:

```bash
./build/lbee_client localhost 9999 rm rm1 tm1 80
./build/lbee_client localhost 9999 rm rm2 tm1 60
./build/lbee_client localhost 9999 rm rm3 tm1 70
```

Arguments:

```
hostname
port
type = rm
rmName
tmName
taskDuration(ms)
```

---

# Behavior

## Successful Commit

1. All RMs send `Prepared`
2. TM sends `Commit`
3. All RMs transition to committed

## Abort on Timeout

If:

* Not all RMs respond in time
  or
* A simulated failure occurs

Then:

* TM sends `Abort`
* RMs transition to aborted

---
