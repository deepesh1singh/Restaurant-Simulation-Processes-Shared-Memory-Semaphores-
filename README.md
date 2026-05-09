# Restaurant Simulation (Processes, Shared Memory, Semaphores)

This project simulates a restaurant using multiple processes and System V IPC.

It models:
- customers arriving over time,
- waiters taking and serving orders,
- cooks preparing food,
- limited table capacity,
- closing-time behavior.

---

## System Model

Processes are split into three programs:

- `cook` -> spawns 2 cook processes
- `waiter` -> spawns 5 waiter processes
- `customer` -> spawns customer processes from `customers.txt`

Shared memory is used for global simulation state, and semaphores synchronize access and signaling.

Time is simulated as:
- `1 minute = 100000 microseconds` (`MINUTE`)
- Simulation starts at `11:00 am`
- Closing cutoff is around `3:00 pm` (`240` simulated minutes after opening)

---

## Build

```bash
make
```

To generate new customer data:

```bash
make db
```

This compiles `gencustomers` and writes `customers.txt`.

---

## Run Order

Use separate terminals:

### Terminal 1
```bash
./cook
```

### Terminal 2
```bash
./waiter
```

### Terminal 3
```bash
./customer
```