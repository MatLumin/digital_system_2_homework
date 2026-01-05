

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


/*
 * a dutcy cycle calculator
 * atmega16
 * compiler: code vision avr
 * written by @matlumin on telegram
*/




#include <mega16.h>
#include <alcd.h>
#include <stdio.h>
#include <delay.h>

// --------- Change this if your CPU clock differs ----------
#define F_CPU 8000000UL //dont change this plz
// use a prescaler that won't overflow too fast
// with 8 MHz and prescaler 8: timer tick = 1 micro second
#define T1_PRESCALER_BITS   (1<<CS11)   // prescaler = 8

// Capture state machine
// 0: waiting for rising edge (t_rise1)
// 1: waiting for falling edge (t_fall)
// 2: waiting for next rising edge (t_rise2)
volatile unsigned char cap_state = 0;

volatile unsigned int t_rise1 = 0;
volatile unsigned int t_fall  = 0;
volatile unsigned int t_rise2 = 0;

volatile unsigned int high_ticks = 0;
volatile unsigned int period_ticks = 0;

volatile bit new_result = 0;

// otpional overflow counter (helps if period/high can exceed 65535 ticks)
volatile unsigned int ovf_count = 0;
volatile unsigned int ovf_at_rise1 = 0;
volatile unsigned int ovf_at_fall  = 0;
volatile unsigned int ovf_at_rise2 = 0;

// timer1 overflow interrupt
interrupt [TIM1_OVF] void timer1_ovf_isr(void)
{
    ovf_count++;
}

// timer1 Input Capture interrupt
interrupt [TIM1_CAPT] void timer1_capt_isr(void)
{
    unsigned int icr = ICR1;  // captured timer value

    // check which edge we are on via ICES1 bit
    // ICES1=1 => rising edge capture
    // ICES1=0 => falling edge capture

    if (cap_state == 0) 
    {
        // fitsrt rising edge
        t_rise1 = icr;
        ovf_at_rise1 = ovf_count;

        // now capture falling edge
        TCCR1B &= ~(1<<ICES1); // falling
        cap_state = 1;
    }
    else if (cap_state == 1) 
    {
        //falling edge (end of high)
        t_fall = icr;
        ovf_at_fall = ovf_count;

        // mow capture next rising edge
        TCCR1B |= (1<<ICES1);  // rising
        cap_state = 2;
    }
    else 
    {
        // mext rising edge (end of period)
        t_rise2 = icr;
        ovf_at_rise2 = ovf_count;

        //comupte ticks using 32-bit arithmetic with overflow extension
        {
            unsigned long rise1_32 = ((unsigned long)ovf_at_rise1<<16) | t_rise1;
            unsigned long fall_32  = ((unsigned long)ovf_at_fall <<16) | t_fall;
            unsigned long rise2_32 = ((unsigned long)ovf_at_rise2<<16) | t_rise2;

            //if signal is clean, these should be ordered rise1 < fall < rise2
            // but handle wrap naturally with 32-bit extended time.
            if (fall_32 >= rise1_32)
            {
                high_ticks = (unsigned int)(fall_32 - rise1_32);
            }
            else 
            {
                high_ticks = (unsigned int)(0);
            }                    

            if (rise2_32 >= rise1_32)
            {
                period_ticks = (unsigned int)(rise2_32 - rise1_32);
            } 
            else        
            {
                period_ticks = (unsigned int)(0);
            }              
        }

        new_result = 1;

        // restart cycle: wait for rising again
        cap_state = 0;
        TCCR1B |= (1<<ICES1); // rising
    }
}

static void timer1_icp_init(void)
{
    // Timer1 normal mode
    TCCR1A = 0x00;

    // noise canceler ON (recommended if signal has noise), start on rising edge
    // set prescaler too
    TCCR1B = (1<<ICNC1) | (1<<ICES1) | T1_PRESCALER_BITS;

    // Clear counter
    TCNT1 = 0;

    // enable input capture interrupt and overflow interrupt
    TIMSK |= (1<<TICIE1) | (1<<TOIE1);

    // clear pending flags
    TIFR |= (1<<ICF1) | (1<<TOV1);
}

void main(void)
{
    char line[17];
    unsigned int duty_x100 = 0; // duty * 100 (i.e., percent with 2 decimals)

    // lcd startup
    lcd_init(16); //black magic
    lcd_clear();
    lcd_gotoxy(0,0);
    lcd_putsf("la duty cycle:");

    // init Timer1 ICP
    timer1_icp_init();


    #asm("sei") //turns global interupts on

    while (1)
    {
        if (new_result)
        {
            unsigned int ht, pt;

            // copy atomically-ish (briefly disable ints)
            #asm("cli")
            ht = high_ticks;
            pt = period_ticks;
            new_result = 0;
            #asm("sei")

            // avoid division by zero
            if (pt != 0)
            {
                // duty (%) with 2 decimals: (ht/pt)*100.00
                // => duty_x100 = ht * 10000 / pt
                duty_x100 = (unsigned long)ht * 10000UL / (unsigned long)pt;

                // display: xx.yy%
                // integer part = duty_x100/100
                // frac part    = duty_x100%100
                sprintf(line, "%3u.%02u%%      ",
                        (unsigned int)(duty_x100/100),
                        (unsigned int)(duty_x100%100));

                lcd_gotoxy(0,1);
                lcd_puts(line);
            }
            else
            {
                lcd_gotoxy(0,1);
                lcd_putsf("waiting");
            }
        }
    }
}
