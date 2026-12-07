/* Modified in this repository; see Git history for details. */
/*
 $Id: extern.h,v 1.2 1995/12/12 16:21:39 alex Exp alex $
 */

#ifndef VCSEXTERN_H
#define VCSEXTERN_H


#include "types.h"	/* for BYTE, ADDRESS, etc. types and structures */
/* #include "proto.h" */

extern char *progname;
extern int   clength[];

/* Keep hot interpreter registers and clocks reachable from one base register. */
struct CpuState {
    /* Thumb-1 byte loads/stores encode offsets from 0 through 31. */
    ADDRESS program_counter;
    BYTE accumulator, x_register, y_register, stack_pointer, status_register;
    CLOCK clock, instruction_clocks;
    unsigned int zero_result, sign_result;
    int carry_flag, overflow_flag, decimal_flag, break_flag, interrupt_flag;
};
extern struct CpuState a26_cpu_state;

extern AppResources app_resources;

/* Debugging */
extern int   hexflg;
extern int   verflg;
extern int   traceflg;
extern int   debugflg;
extern int   runflg;

extern int   autodump;
extern int   reuflg;


/* Memory */

extern int module;

/* Keyboard & joystick */

#ifdef JOYSTICK
extern void joystick(void) ;
extern void joyini(void) ;
extern void joyclose(void);

extern int joyfd ;
#endif

#endif





