/*
#######################          ######################
################     #############     ################
############      ####################     ############
###########  #############################   ##########
#########  #################################   ########
######   #####################################   ######
#####                                              ####
##### # ##########  ######    #####  ######### ##   ###
####  ## #########  ##### # # #####  ######## ####  ###
##  ##### ########  #### ## #   ###  ####### # ### # ##
#   #####  #######  #### ## ## ####  ######  #######  #
#  ####### #######  ### ### ###  ##  ###### ######### #
   ######## ######  ### ### ###  ##  ##### ##########  
   #########  ####  ## #### ####  #  #### ###########  
   ########## ####  ## #### ####  #  ### ############  
   ###########  ##  # ##### #####    ## #############  
   ############  #   ###### ######   # ##############  
   ############      ###### ######     ##############  
#  ##############                    ################ #
#   ##############  ##############  ################  #
##   #############   ############   ##############   ##
####  #############   ###########  ###############  ###
##### ############### ##########  ###############  ####
#####   ############## ########  ##############   #####
#######   ############# ###### ##############    ######
#########  ############# #### ##############   ########
###########   ########### ## #############  ###########
############      #######    #########     ############
################     #####  ######     ################
#######################          ######################
*/

/*******************************************************
 * ATmega16 + CodeVisionAVR
 * Button A (PD2): start/reset timer
 * Button B (PD3): show elapsed time on LCD
 *
 * Timer1 CTC -> 1ms tick
 written by @matlumin from telegram 
 *******************************************************/

#include <mega16.h>
#include <delay.h>
#include <alcd.h>
#include <stdio.h>


#define CPU_CLOCK 16000000UL  

#define BUTTON_A_PIN   PIND.2
#define BUTTON_B_PIN   PIND.3


volatile unsigned long time_passed_since_last_button_A_press = 0;
volatile unsigned char is_timer_running = 0;

// Timer1 Compare A interrupt: fires every 1 ms
interrupt [TIM1_COMPA] void timer_on_fire(void) 
{
    if (is_timer_running)
        time_passed_since_last_button_A_press++;
}

// Configure Timer1 to generate 1ms interrupts (CTC)
void timer1_init_1ms(void)
{
    unsigned int ocr = (unsigned int)((CPU_CLOCK / 64UL / 1000UL) - 1UL);
    TCCR1A = 0x00;
    TCCR1B = (1<<WGM12) | (1<<CS11) | (1<<CS10); // CTC, clk/64
    OCR1A  = ocr;
    // Enable Timer1 Compare A interrupt
    TIMSK |= (1<<OCIE1A);
}

// Simple button press detect with debounce (active-low)
unsigned char is_A_button_pressed(void)
{
    if (BUTTON_A_PIN == 0)
    {
        delay_ms(25);
        if (BUTTON_A_PIN == 0)
        {
            while (BUTTON_A_PIN == 0) { } // wait release
            delay_ms(25);
            return 1;
        }
    }
    return 0;
}

unsigned char is_B_button_pressed(void)
{
    if (BUTTON_B_PIN == 0)
    {
        delay_ms(25);
        if (BUTTON_B_PIN == 0)
        {
            while (BUTTON_B_PIN == 0) { } // wait release
            delay_ms(25);
            return 1;
        }
    }
    return 0;
}

void lcd_show_time(unsigned long ms)
{
    char line[17];

    unsigned long total_seconds = ms / 1000UL;
    unsigned int minutes = (unsigned int)(total_seconds / 60UL);
    unsigned int seconds = (unsigned int)(total_seconds % 60UL);
    unsigned int msec    = (unsigned int)(ms % 1000UL);

    lcd_clear();
    lcd_gotoxy(0, 0);

    // Format: MM:SS.mmm
    sprintf(line, "%02u:%02u.%03u", minutes, seconds, msec);
    lcd_gotoxy(0, 1);
    lcd_puts(line);
}

void main(void)
{
    // ===== GPIO setup =====
    // PD2, PD3 as inputs
    DDRD &= ~((1<<DDD2) | (1<<DDD3));

    // Enable pull-ups on PD2, PD3
    PORTD |= (1<<PORTD2) | (1<<PORTD3);

    // ===== LCD init =====
    lcd_init(16);

    // ===== Timer init =====
    timer1_init_1ms();

    // Enable global interrupts
    #asm("sei")

    lcd_clear();
    lcd_puts("Press A to");
    lcd_gotoxy(0, 1);
    lcd_puts("start...");

    while (1)
    {
        if (is_A_button_pressed())
        {
            // Start/reset timer
            time_passed_since_last_button_A_press = 0;
            is_timer_running = 1;
            lcd_clear();
            lcd_puts("timing :)");
            lcd_gotoxy(0, 1);
            lcd_puts("Press B show");
        }

        if (is_B_button_pressed())
        {
            unsigned long snapshot;
            #asm("cli")
            snapshot = time_passed_since_last_button_A_press;
            #asm("sei")
            lcd_show_time(snapshot);
        }
    }
}
