#pragma once
#include <strings.h>

enum Phase { BOOT, INTRO, MENU, CAR, TUTORIAL, LOAD, DRIVE };

static inline unsigned td_next_phase(unsigned current,const char *name) {
    if (!strcasecmp(name,"englis30.xmv") || !strcasecmp(name,"cri_rw30.xmv") ||
        !strcasecmp(name,"Titles30.xmv")) return INTRO;
    if (!strcasecmp(name,"_femain.rws")) return MENU;
    if (!strcasecmp(name,"CAR1.bgv")) return CAR;
    if (!strcasecmp(name,"TrD_ENG.xmv")) return TUTORIAL;
    /* Streaming can reopen the track without loading another ident bank. */
    if (!strcasecmp(name,"crash1.rws")) return current==DRIVE ? DRIVE : LOAD;
    if (current==LOAD && (!strcasecmp(name,"ident0.awd") || !strcasecmp(name,"ident1.awd"))) return DRIVE;
    return current;
}
