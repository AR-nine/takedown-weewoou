/* Compile the exact production kernels and unmodified local translations in
 * one test unit. No generated code or original data enters the repository. */
#define TD_HLE 1
#include "../src/game_hle_hooks.c"
/* Test callbacks consume exactly the ABI arguments of the downstream
 * lane change routines. Keep their return addresses and outputs observable. */
void sub_001A9360(void){
    XR_RECOMP_CONTEXT();
    SET_LO8(g_eax,1);g_esp+=16;
}
void sub_001A9600(void){
    XR_RECOMP_CONTEXT();
    SET_LO8(g_eax,1);g_esp+=12;
}
bool td_fixture(unsigned va,bool native) {
#define PAIR(id) case 0x##id: if(native) fast_##id(); else oracle_##id();return true
    switch(va){
        PAIR(00011570); PAIR(00031330);
        PAIR(001066A0); PAIR(00106590);
        PAIR(00114270); PAIR(00106500);
        PAIR(001A9170); PAIR(0002C0D0);
        default: return false;
    }
}
