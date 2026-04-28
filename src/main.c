/**
 * main.c
 *
 *  Created on: 4/28/2026
 *  Author    : Team32
 *
 *  Project 3: The Auto-Cooler
 *  Closed-loop temperature control system on STM32F401VE
 */

#include "App.h"

int main(void)
{
    App_Init();

    while (1)
    {
        App_Run();
    }

    return 0;
}
