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
/*****************************************************
written by #matlumin from telegram
  atmega16
  compiler : codevison avr

  keypad wiring:
    Rows: PC0..PC3 (outputs)
    Columnss: PC4..PC7 (inputs with pull-ups)

  Keymap used:
    [1] [2] [3] [+]
    [4] [5] [6] [x]
    [7] [8] [9] [-]
    [C] [0] [E] [/]

    //note the + here acts as an enter button

    //yes i spent 3 mins drawing this

  Frequency input: 1..10  (interpreted as kHz)
  Duty input     : 5..95  (percent)
*****************************************************/

#include <mega16.h>
#include <delay.h>
#include <stdint.h>

#define F_CPU_HZ 8000000UL   //dont tiuch this!!!!!

// -------- Keypad low-level --------
static const char keymap[4][4] = {
    {'1','2','3','+'},
    {'4','5','6','x'},
    {'7','8','9','-'},
    {'C','0','E','/'}
};

static void keypad_init(void)
{
    // PC0..PC3 = outputs (rows)
    DDRC = (DDRC & 0xF0) | 0x0F;

    // PC4..PC7 = inputs (cols) with pull-ups enabled
    DDRC &= 0x0F;
    PORTC |= 0xF0;

    // defaault rows HIGH
    PORTC |= 0x0F;
}

// returns 0 if no key, otherwise the character
static char keypad_getkey(void)
{
    uint8_t r, c;//row and coumin representitives
    uint8_t col;

    // set all rows HIGH
    PORTC |= 0x0F;

    for (r = 0; r < 4; r+=1)
    {
        // drive one row LOW
        PORTC |= 0x0F;
        PORTC &= ~(1 << r);

        delay_us(23);

        col = PINC & 0xF0; // read columns (PC4..PC7)

        // if any column is low -> key pressed
        if (col != 0xF0)
        {
            //find which column
            for (c = 0; c < 4; c++)
            {
                if (!(PINC & (1 << (c + 4))))
                {
                    // debounce preventation
                    delay_ms(20);
                    while (!(PINC & (1 << (c + 4))))
                        ; // wait release
                    delay_ms(20);

                    // Restore rows HIGH
                    PORTC |= 0x0F;

                    return keymap[r][c];
                }
            }
        }
    }

    // reset rows to HIGH
    PORTC |= 0x0F;
    return 0;
}

//waits until a key is pressed
static char keypad_waitkey(void)
{
    char k;
    do 
    {
        k = keypad_getkey();
    } while (k == 0);
    return k;
}

// reads an integer terminated by '+'.
// Only accepts digits; 'C' clears.
// Enforces [minv..maxv] (keeps asking until valid).
static uint16_t read_number_plus(uint16_t minv, uint16_t maxv)
{
    uint16_t val = 0;
    char k;

    while (1)
    {
        k = keypad_waitkey();

        if (k >= '0' && k <= '9')
        {
            // build number (limit to something reasonable)
            if (val < 1000)
                val = (uint16_t)(val * 10 + (k - '0'));
        }
        else if (k == 'C')
        {
            val = 0;
        }
        else if (k == '+')
        {
            if (val >= minv && val <= maxv)
            {
               return val; 
            }
                

            // invalid -> reset and retry
            val = 0;
        }
        // other keys ignored
    }
}

// -------- PWM (Timer1 OC1A) --------
//
// Fast PWM, TOP=ICR1, output on OC1A (PD5)
// Frequency: f = F_CPU / (prescaler * (1+ICR1))
//
// We will use prescaler = 8 (good for 1..10 kHz at 8MHz).
//
static void pwm_init(void)
{
    // OC1A is PD5 on ATmega16
    DDRD |= (1 << 5);

    // Fast PWM mode 14: WGM13:0 = 1110 (TOP=ICR1)
    // Clear OC1A on compare match, set at BOTTOM (non-inverting) -> COM1A1=1
    TCCR1A = (1 << COM1A1) | (1 << WGM11);
    TCCR1B = (1 << WGM13) | (1 << WGM12);

    // Start with prescaler 8
    TCCR1B |= (1 << CS11);
}

static void pwm_set_khz_and_duty(uint16_t freq_khz, uint16_t duty_percent)
{
    // convert khz to hz
    uint32_t freq_hz = (uint32_t)freq_khz * 1024UL;

    // prescaler = 8
    const uint32_t presc = 8UL;

    // TOP = (F_CPU / (presc * freq)) - 1
    // ensure it fits 16-bit (it will for 1..10 kHz at 8MHz, presc=8)
    uint32_t top32 = (F_CPU_HZ / (presc * freq_hz)) - 1UL;
    if (top32 > 65535UL) top32 = 65535UL;
    if (top32 < 1UL) top32 = 1UL;

    uint16_t top = (uint16_t)top32;

    // OCR1A for duty (non-inverting):
    // duty = (OCR1A+1)/(TOP+1)
    // => OCR1A = ((TOP+1)*duty/100) - 1
    uint32_t ocr32 = ((uint32_t)(top + 1) * (uint32_t)duty_percent) / 100UL;
    if (ocr32 == 0) ocr32 = 1; // keep it nonzero
    ocr32 -= 1;

    if (ocr32 > top) ocr32 = top;

    // update registers safely (order: TOP first, then OCR)
    ICR1  = top;
    OCR1A = (uint16_t)ocr32;
}

void main(void)
{
    uint16_t f_khz;
    uint16_t duty;

    keypad_init();
    pwm_init();

    // default output (optional)
    pwm_set_khz_and_duty(1, 50);

    while (1)
    {
        // frequency: 1..10 (kHz)
        f_khz = read_number_plus(1, 10);

        // duty: 5..95 (%)
        duty  = read_number_plus(5, 95);

        pwm_set_khz_and_duty(f_khz, duty);

        // loop back and allow new settings
    }
}
