#pragma once
/* Inclusive wall times. Contacts are nested inside the vehicle update.
 * The two driver scopes include useful work as well as waits. */
typedef struct { unsigned long long start; unsigned slot; } TdPhase;
TdPhase td_phase_enter(unsigned slot);
void td_phase_leave(TdPhase *scope);
#define TD_PHASE(slot) TdPhase td_timer __attribute__((cleanup(td_phase_leave)))=td_phase_enter(slot)
#define TD_TIMED(slot,expr) do{TD_PHASE(slot);expr;}while(0)
