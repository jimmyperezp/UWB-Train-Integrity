/*CYCLE DATA

Everything the chain token passing (section 1: Coordinator.ino) gathers in one cycle, handed to the other modules
at the end of the cycle (END_CYCLE --> processCycle()):

	1. CHAIN TOKEN PASSING (Coordinator.ino)   Radio, FSM, token, data reports --> fills CycleData
	2. COMPOSITION (composition.h)            Uses the chain order of CycleData --> stored composition
	3. MODEL INPUTS (model_inputs.h)          Uses CycleData + the composition --> references, RAW_DATA row, 25 inputs

The modules only read CycleData: they don't use any variable of Coordinator.ino. CycleData only points to the
coordinator's arrays (measures, blocks, chain order): it is valid until the measures are reset at the end of the cycle.
*/

#pragma once

#include "DW1000Ranging.h"   // Measurement, NodeBlock

struct CycleData {

	uint32_t cycle;						// Cycles completed since startup
	unsigned long end_time_ms;			// millis() when the cycle ended
	unsigned long duration_ms;			// Real duration of the cycle

	uint8_t coordinator;				// Coordinator's short address header
	int16_t son;						// Node that accepted the coordinator's token (-1: none)

	const uint8_t* chain_order;			// Nodes of this cycle in the order of the train, without the coordinator (from the report)
	uint8_t chain_order_length;

	const Measurement* measurements;	// Measures table: the ones taken this cycle are active (own and reported)
	uint8_t amount_measurements;

	const NodeBlock* blocks;			// Blocks of this cycle's data report, in the order they arrived
	uint8_t amount_blocks;

	float coordinator_acc[2];			// Coordinator's own IMU (acc x, y) [m/s^2]
};

// Index of this cycle's measure between a and b (in any direction), or -1 if there isn't one
int cycleMeasureBetween(const CycleData &data, uint8_t a, uint8_t b);

// Index of the node's block in this cycle's data report, or -1 if it didn't arrive
int cycleBlockOf(const CycleData &data, uint8_t short_addr);
