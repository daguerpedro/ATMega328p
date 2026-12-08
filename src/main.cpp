#define F_CPU 16000000UL

#include "system.h"

int main()
{    
    System& sys = System::getInstance();
    
    cli();
    sys.startDevices();
    sys.startPeripherals();
    sei();

    sys.run();
}