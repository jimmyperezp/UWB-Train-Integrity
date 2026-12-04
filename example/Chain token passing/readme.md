# Token Passing Chain

> <img src="https://cdn.worldvectorlogo.com/logos/arduino-1.svg" alt="arduino" align="right" width="60" height="60"/> Linear token passing network: every device gets the chance to range, and all of the measurements are gathered in the coordinator in every cycle.  
On top of that, the coordinator analyzes the **composition of the train** (which wagons form it and in which order) and prepares the inputs of the **TinyML model** that classifies the state of the train.

<br>

### Index

1. [Example's goal](#examples-goal)
2. [FSM](#fsm)
3. [Data report](#data-report)
4. [Train composition](#train-composition)
5. [Link references](#link-references)
6. [Model inputs and AI prediction](#model-inputs-and-ai-prediction)
7. [Files of the example](#files-of-the-example)
8. [Configuration and serial outputs](#configuration-and-serial-outputs)
9. [WIP: pending changes / possible upgrades](#wip-pending-changes--possible-upgrades)

<br><br>

### Example's goal

The previous example (Hub & Spoke coordination) had a main limitation: the maximum measurable length.  
The coordinator handed off the initiator turn only to the devices it reached. Any device placed further along, outside of the coordinator's reach, never got the chance to range.  
This results in a big distance limitation: the measured length was, at most, coordinator-node + node-node (two "connections").

<p align="center">
<img src="../../extras/images/Coordinator-centered%20topology.png" alt="Coordinator-centered topology" width="300" height="300"/>
<img src="../../extras/images/Hub%20%26%20Spoke%20Topology.png" alt="Hub & Spoke topology" width="350" height="350"/>
</p>

<p align="center">(Both images show coordinator-centered topologies. The right one is a hub & spoke topology by definition)</p>

<br>

In a real train, the number of wagons can clearly be greater than 2. That's why this solution was developed.

It increases the capabilities of the nodes. Before, they could only range and, once they finished, send their data back to the coordinator.  
Now, nodes can also hand off the turn to range to further nodes along the way. From now on, this handoff is called *passing the token*.

The nodes must save their "parent" (the device that sent them the token) and pass the token to the closest "son" they can reach.  
Every time the token is sent, the sender "turns off" its ranging: it won't answer the polls of the device that has the token. This way, that device only gets answers from devices further along the line. The token only moves forward: it can't go backwards or get lost in the chain.

The token travels "down" the line. When it reaches a node that doesn't discover any more devices, that node is the TAIL of the train.  
The tail then builds the data report with its own data and sends it to its parent. Each parent adds its own data and passes the report on, until it reaches the coordinator.

<br>
<p align="center">
<img src="../../extras/images/Token%20handoff%20%26%20report.png" alt="Token passing topology" width="800" height="600"/>
</p>

<br><br>

### FSM

The FSM follows the steps shown in the following diagram:

<p align="center">
<img src="../../extras/images/Token%20passing%20FSM%20(1).png" alt="Token passing FSM" width="300" height="400"/>
</p>

This diagram shows the main states shared by both types of boards (coordinator and nodes). A few key points:

- The token is handed off to the closest node, chosen by comparing the measurements done in the ranging state.
- If a device doesn't answer the polls or the token handoff, it is marked as inactive, and it won't be targeted for ranging or token handoffs until the next cycle.
- Every message is sent via unicast (polls, token handoffs, token handoff ACKs, data reports and data report ACKs).
- After the "Wait for return" state, the coordinator and the nodes follow different paths:
    - Nodes: after receiving the data report from their son, they add their own data and send the report to their parent (states "Return to parent" and "Wait for return to parent ACK", not shown in the diagram).
    - Coordinator: once it receives the report, it processes the cycle (composition, references, model inputs) and shows the results.
- If no report arrives while waiting for the return, the line is cut at that point and the devices act as if they were the tail:
    - Nodes send their own data to their parents, without waiting for their sons.
    - The coordinator processes the cycle with its own measurements only.

<br><br>

### Data report

The report type is chosen by the coordinator and travels with the token (`REPORT_TYPE` in *Coordinator.ino*). Currently, the only type is **`DATA_REPORT_MODEL`**, designed to feed the TinyML model. Its format is defined in *src/DW1000Ranging.h*:

```
[MAC (9)][type (1)][N (1)] + N node blocks

Node block: [address (1)][control (1)][son: address (1) + distance (2)][grandson: address (1) + distance (2)][acc x (2)][acc y (2)]
```

- There is **one block per node**. Each node puts its own block first, in front of the blocks received from its son. This way, the report reaches the coordinator **in the order of the train**: `[W1][W2][W3][W4]`.
- Each block carries up to **two measures**:
    - **Son**: the distance to the node that accepted this node's token.
    - **Grandson**: the distance to the son of its son, if this node could measure with it. It adds redundancy: if a link fails, its two ends are still related through the two-hop measures.
- The control byte says how many measures the block has (0 for the tail, 1 with only the son, 2 with son and grandson). Blocks are 6, 9 or 12 bytes long.
- Distances travel in cm (`uint16`) and accelerations in mm/s² (`int16`), saturated to their ranges.
- **Acceleration** (x and y): read by `readImu()` in *Node.ino*. The current boards don't have an IMU, so it is 0 for now; when the sensor is added, only that function has to be filled in.

<br><br>

### Train composition

> Files: *composition.h* / *composition.cpp*

Every cycle reveals the chain. As the report arrives in the order of the train, the coordinator reads the order of the nodes from it (`chain_order`) and builds the **observed chain**: `C1 > B1 > B2 > B3 > B4`. If no report arrives, the observed chain is the coordinator and the node that accepted its token (if any).

The observed chain is compared with the **stored composition**:

| Result | Meaning | Action |
|---|---|---|
| `EQUAL` | Same devices, same order | Nothing |
| `MISSING` | Some stored devices were not observed | It's an **observation** (loss of communication or a rupture), **never** a composition change: the composition is kept |
| `NEW_DEVICES` | Every stored device is there, plus new ones | A wagon was coupled: candidate change |
| `REORDERED` | Same devices, different order | Candidate change |

How the stored composition is updated:

- **Startup**: during the first `COMPOSITION_WINDOW_CYCLES` cycles (30), the composition is open. Any observed chain that doesn't lose devices replaces it straight away. Afterwards, the composition is **consolidated**.
- **Normal operation**: a `NEW_DEVICES` or `REORDERED` chain opens a **candidate**. If the same candidate is observed during `COMPOSITION_WINDOW_CYCLES` consecutive cycles, it is **adopted**. Otherwise, it is discarded.

This module doesn't use the radio: it only receives the order of each cycle, so it doesn't depend on the report format and can be tested on a PC.

<br><br>

### Link references

> Files: *link_references.h* / *link_references.cpp*

The model doesn't receive raw distances, but how far each one is from its usual value (`deviation_m = measured distance - reference`). This way, it doesn't learn "21 m is OK", but "variations of a few cm are normal", and it works with any wagon length.

A reference is kept for **every pair of devices** of the composition: each link (consecutive devices, e.g. B2-B3) and each two-hop pair (a node with its grandson, e.g. B1-B3).

- **Calibration**: each pair uses its first `LINK_REF_SAMPLES` measures (30). It counts measures, not cycles: a cycle in which the pair isn't seen doesn't count.
- While calibrating, the reference is the **median** of the measures received so far. It is used once there are at least `LINK_REF_MIN_SAMPLES` (3); before that, the deviation is 0.
- After 30 measures, the reference is **fixed** and never changes again.
- References are stored **by pair of devices**, not by position. If the composition changes, the pairs that still exist keep their reference, and only the new ones calibrate.
- For every pair, the module also counts how many consecutive cycles it has gone unseen (`unseen_cycles`, capped at `UNSEEN_CYCLES_CAP` = 10), another input of the model.
- **Observed pairs outside the composition** (e.g. a new device, or one that replaces another, while the change isn't adopted): their references are calibrated too, with the same rules, and they're shown in the LINKS section marked as *not in composition*. They **don't enter the model** (its inputs only come from the stored composition), but if the change is adopted they arrive already calibrated. When the table is full, their slots are the first ones to be reused.

The same calibration is applied by the Python scripts that build the training datasets (*extras/AI Integration*), so the model receives the same values on the board as in training.

<br><br>

### Model inputs and AI prediction

> Files: *model_features.h* / *model_features.cpp* · Model: Edge Impulse Arduino library (`detecci_n_de_estados_inferencing.h`), installed apart

Each cycle, the coordinator turns its data into the **25 inputs** of the model, in the same order as the training CSVs:

- **Raw row** (`RawRow`): the observation of the cycle placed in fixed positions (`c`, `w1`…`w4`: coordinator + 4 wagons), with each link, each two-hop pair and the acceleration of each vehicle. It can be printed as a CSV row (`RAW_DATA:`), which *grabador_serie.py* (*extras/AI Integration*) reads to build the raw datasets.
- **Features**: computed from the raw row and the link references:
    - For each link (`c_w1`, `w1_w2`, `w2_w3`, `w3_w4`): `seen`, `unseen_cycles`, `deviation_m`, `acc_x_diff_ms2` (difference of longitudinal acceleration between the two vehicles).
    - For each two-hop pair (`c_w2`, `w1_w3`, `w2_w4`): `seen`, `unseen_cycles`, `deviation_m`.
    - Whatever wasn't received is 0.

With `AI_DEPLOYMENT` enabled, the coordinator runs the model with these inputs every cycle and shows the predicted state of the train in the PREDICTION module of the cycle block (see below). At startup, it checks that the model expects exactly 25 inputs; if not, predictions are disabled.

The prediction is marked as **provisional** while any reference used by the model is still being established: the pair exists, has measures, and its reference isn't fixed yet (fewer than 30 measures). This happens in the first ~30 cycles after startup and, for a while, after a composition change if the new pairs didn't arrive already calibrated. Positions that don't exist in the train (shorter than 5 devices) and pairs never seen don't make it provisional: the model already gets them as "not seen".

**Coordinator sections.** The coordinator is split in three sections, each one depending only on itself and on what it receives:

| Section | Files | Input | Output |
|---|---|---|---|
| 1. Chain token passing | *Coordinator.ino* | Radio: measures, token, data reports | `CycleData`: this cycle's measures, report blocks, chain order, son, duration, own IMU |
| 2. Composition | *composition.h / .cpp* | The chain order of `CycleData` | Stored composition, comparison and event |
| 3. Model inputs | *model_inputs.h / .cpp* (with *link_references* and *model_features*) | `CycleData` + the stored composition | References, `RAW_DATA` row and the 25 inputs |

Section 1 doesn't use the other two. Section 3 needs section 2 (the model needs a stable order of positions); section 2 works without section 3. The serial outputs only show their results.

**Order of each cycle** (`processCycle()`, at the end of the cycle):

1. Data of the cycle (`collectCycleData()`).
2. Composition: build the observed chain and update the stored composition.
3. Model inputs (`updateModelInputs()`): references of every pair of the composition and of the observed pairs that aren't in it, then the raw row and the 25 inputs.
4. Serial outputs: the cycle block (with the AI prediction, if enabled) and the `RAW_DATA` row.

Step 3, and the AI prediction, only exist with `DATA_REPORT_MODEL` (`USE_TINYML_MODEL`); the composition works with any report type.

<br><br>

### Files of the example

| File | Content |
|---|---|
| *Coordinator/Coordinator.ino* | Section 1: coordinator FSM (discovery, ranging, token handoff, waiting for the report). Also the cycle processing and the serial outputs |
| *Coordinator/cycle_data.h / .cpp* | `CycleData`: the data of each cycle, handed from section 1 to the other two |
| *Coordinator/composition.h / .cpp* | Train composition: observed chain, comparison and update of the stored composition |
| *Coordinator/link_references.h / .cpp* | Reference distance and unseen cycles of every pair of devices |
| *Coordinator/model_inputs.h / .cpp* | Section 3: updates the references, builds the raw row and computes the 25 inputs every cycle |
| *Coordinator/model_features.h / .cpp* | Raw row format and the 25 model inputs |
| *Node/Node.ino* | Node FSM: ranging, token handoff to its son, building its block and forwarding the report to its parent |
| *src/DW1000Ranging.h / .cpp* (library) | Messages, `DATA_REPORT_MODEL` format, encoding and decoding |
| Edge Impulse Arduino library (installed apart, not in this repository) | Exported TinyML model. Only compiled with `AI_DEPLOYMENT = true` |

<br><br>

### Configuration and serial outputs

At the top of *Coordinator.ino*:

| Define | Default | What it does |
|---|---|---|
| `REPORT_TYPE` | `DATA_REPORT_MODEL` | Report type requested to the nodes |
| `READABLE_OUTPUT` | `true` | LINKS, INACTIVE MEASURES and IMU DATA modules of the cycle block |
| `COMPOSITION_OUTPUT` | `true` | COMPOSITION module of the cycle block: stored and observed composition |
| `RAW_DATA_OUTPUT` | `true` | One CSV row per cycle (`RAW_DATA:`) to build datasets |
| `FEATURES_OUTPUT` | `false` | The 25 model inputs of each cycle (only for debugging) |
| `AI_DEPLOYMENT` | `false` | Runs the TinyML model every cycle. PREDICTION module of the cycle block |
| `DEBUG_COORDINATOR` | `false` | Debug messages of the FSM |

**Cycle block.** Every cycle, the coordinator prints one block made of independent modules (each one enabled by its define), followed by the `RAW_DATA` row:

```
=========================== CYCLE 47 | 299 ms ===========================
 COMPOSITION                                          <- COMPOSITION_OUTPUT
   Stored:   C1 > B4 > B2 > B3   (consolidated)
   Observed: C1 > B4 > B2   --> missing devices

                                 Cycle 7/20                   <- READABLE_OUTPUT

 LINKS           DISTANCE   REFERENCE                  HOP     <- READABLE_OUTPUT
   C1-B4           0.37 m   0.39 m (fixed)               1
   B4-B2           1.18 m   1.16 m (fixed)               1
   B2-B3         NOT SEEN   1.12 m (fixed)               1   unseen for 2 cycles
   C1-B2           0.40 m   0.40 m (fixed)               2
   B4-B3         NOT SEEN   1.07 m (fixed)               2   unseen for 2 cycles

 INACTIVE MEASURES (not repeated this cycle)          <- READABLE_OUTPUT
   B2-B3       unseen for 2 cycles
   B4-B3       unseen for 2 cycles
   C1-B3

 IMU DATA      acc x, y [m/s2]                        <- READABLE_OUTPUT
   B4          0.000, 0.000
   B2          0.000, 0.000

 PREDICTION     OK                                    <- AI_DEPLOYMENT
   OK                97.4 %
   LOST_INTEGRITY     2.6 %
   inference         3.21 ms
============================================================================
RAW_DATA:47,...                                       <- RAW_DATA_OUTPUT
```

- **Cycle k/N**: position of the cycle in the coordinator's re-discovery period (`UPDATE_DISCOVERY_ATTEMPTS`). On the cycle that runs a discovery phase, `Cycle N/N. Re-discovery` (those cycles last longer). The nodes count their own periods, so their re-discoveries can land on other cycles.
- **LINKS**: every distance of the cycle, ordered by hop. The first device of each pair is the one that measured (nodes only measure downstream). It includes the links and two-hop pairs of the stored composition (seen or not), the observed pairs that aren't in it (*not in composition*) and the coordinator's own measures 3+ hops away (*hop N not used by the model*). The node measures 3+ hops away don't travel in the report.
- **INACTIVE MEASURES**: measures of previous cycles not repeated in this one; for the pairs of the composition, also how many cycles they have gone unseen.
- **PREDICTION**: winning class (`UNCERTAIN` below the confidence threshold), probability of each class and inference time. `(provisional: references calibrating)` while a reference of the model is being established.

At the top of *Node.ino*, `DEVICE_ADDR` sets the address of the node (a different one for each board). It can also be set from outside without editing the code, e.g. with one PlatformIO environment per board:

```ini
[env:B1]
build_flags = '-DDEVICE_ADDR="B1:00:5B:D5:A9:9A:E2:9C"'
```

Composition, calibration and model constants are at the top of their *.h* files (`COMPOSITION_WINDOW_CYCLES`, `LINK_REF_SAMPLES`, `LINK_REF_MIN_SAMPLES`, `UNSEEN_CYCLES_CAP`). The calibration values must match the ones used by the Python scripts to build the datasets.

<br><br>

### WIP: pending changes / possible upgrades

- **Cycle time**: the target is a complete cycle in under 250 ms. Under good conditions (LOS) cycles take about 400-500 ms.
- **Line cut**: after a wait-for-return timeout, the line is cut at that point and the measures of the devices placed afterwards are lost for that cycle. This could be handled differently.
- **IMU**: the current boards don't have one, so the accelerations travel as 0. The model needs them to work properly.
- **Model size**: the model inputs use fixed positions for 5 vehicles (coordinator + 4 wagons). The composition and references work with any length, but longer trains need a model with more inputs.
- **References table**: `MAX_LINK_REFS` (12) is enough for 5 devices, including the observed pairs outside the composition during a change. For longer trains it must grow (each device adds up to two pairs). If it fills up, `ERROR: References table full` is printed.

<br><br>
------

Author: Jaime Pérez Pérez  
Last updated: 18/11/2026
<img src="https://github.com/jimmyperezp/Programacion_de_sistemas/blob/main/logo%20escuela.png" align="right" alt="logo industriales" width="300" height="80"/>
