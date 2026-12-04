/*MODEL INPUTS

Section 3 of the coordinator: everything the TinyML model needs, computed from the data of the cycle (CycleData,
section 1) and the stored composition (section 2). It doesn't use any variable of Coordinator.ino: it keeps its own
state (the references table, this cycle's row and the 25 inputs) and gives read access to it.

Every cycle (updateModelInputs):
	1. References: every link and two-hop pair of the stored composition, and the observed pairs that aren't in it
	   (see link_references.h). The observed pairs outside the composition don't enter the model, but this way they
	   arrive already calibrated if the composition is adopted.
	2. RAW_DATA row: this cycle's measures and IMU in the fixed positions of the composition (c, w1..w4).
	3. The 25 model inputs, computed from the row and the references (see model_features.h). The references are
	   updated BEFORE, so the inputs include this cycle (as in Python).

It can't work without the composition: the model needs a stable order of positions.
*/

#pragma once

#include "cycle_data.h"
#include "composition.h"
#include "link_references.h"
#include "model_features.h"

void initModelInputs();

// Updates the references, builds this cycle's row and computes the 25 inputs
void updateModelInputs(const CycleData &data, const Chain &composition, const Chain &observed);

const RawRow& modelRow();						// This cycle's row (printed as RAW_DATA)
float* modelFeatures();							// This cycle's 25 inputs (NUM_FEATURES)
LinkReference* findModelReference(uint8_t a, uint8_t b);	// Reference of a pair, or nullptr

// True if a reference used by the model is still being established: the pair exists, has measures, and its
// reference isn't fixed yet (fewer than LINK_REF_SAMPLES). Positions that don't exist in the train (shorter than
// RAW_VEHICLES) and pairs never seen are NOT calibrating: the model already gets them as "not seen".
bool modelReferencesCalibrating();
