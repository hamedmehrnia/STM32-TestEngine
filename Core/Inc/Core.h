#ifndef CORE_H
#define CORE_H

// this file is the brain, it decides what to do with every line that comes in
void Core_Init(void);

// call this every loop, it checks for new lines and runs the state machine
void Core_Process(void);

#endif
