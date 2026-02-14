/*
 * main.c
 *
 *  Created on: Nov 5, 2025
 *      Author: Visakhan
 */



#include <stdbool.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>

#include "rf24.h"
#include "rf24_config.h"



/*************** DEFINES & MACROS *******************/

#define CONFIG_TIMER0_USED			0
#define CONFIG_TIMER1_10BIT_PWM		1
#define CONFIG_LED_USED				1

#define LED_INIT()			(DDRB |= 0x03)	/* PORTB [0:1] - LED */
#define LED_RED_OFF()		(PORTB |= (1 << 1))
#define LED_YEL_OFF()		(PORTB |= (1 << 0))
#define LED_RED_ON()		(PORTB &= ~(1 << 1))
#define LED_YEL_ON()		(PORTB &= ~(1 << 0))
#define LED_RED_TOGGLE()	(PORTB ^= (1 << 1))
#define LED_YEL_TOGGLE()	(PORTB ^= (1 << 0))



/************** FUNCTION DECLARATIONS ***************/
static void AVR_Init(void);


/******************** VARIABLES **********************/

static uint8_t addr[CONFIG_RF24_ADDR_LEN] = CONFIG_RF24_ADDRESS;
static uint8_t rx_buf[CONFIG_RF24_STATIC_PL_LENGTH];
//static uint8_t dac_buf[CONFIG_RF24_STATIC_PL_LENGTH];
//volatile static bool rx_flag;

int main(void)
{
	uint8_t rx_len = 0;
	uint16_t pkt_cnt = 0;

	AVR_Init();

	while(1)
	{
		rf24_receive_packet(rx_buf, &rx_len);
		if (rx_len) {
			 /* First sample */
#if CONFIG_TIMER0_USED
			OCR0 = rx_buf[0];
#else
#if CONFIG_TIMER1_10BIT_PWM
			OCR1A = rx_buf[0] + 384;
#else
			OCR1AL = rx_buf[0];
#endif
#endif
			TCCR2 |= 0x2;  /* Start timer with prescaler 8 */
			pkt_cnt++;
			if (pkt_cnt > 4000) {
				pkt_cnt = 0;
#if CONFIG_LED_USED
				LED_RED_TOGGLE();
#endif
			}
		}
	}
}



static void AVR_Init(void)
{

	LED_INIT();

	/* Power on delay */
	LED_RED_ON();
	LED_YEL_ON();
	_delay_ms(50);
	LED_RED_OFF();
	LED_YEL_OFF();

	/* enable interrupts globally */
	sei();

	/* Initialize RFM70 module */
	rf24_init(RF24_MODE_PRX, addr);

	/* Setup Timer2 with interrupt at frequency of 16 kHz (16MHz/8/125) */
	OCR2 = 124;
	TIMSK |= (1 << OCIE2);
	TCCR2 = (1 << WGM21); /* Set Timer2 in CTC mode */

#if CONFIG_TIMER0_USED
	/* Set up Timer0 in Fast PWM mode */
	DDRB |= (1 << PB3);  /* Set OC0 pin as output */
	TCCR0 = (1 << WGM01)|(1 << WGM00)|(1 << COM01)|0x1;  /* Start Timer0 in Fast PWM mode, Prescaler = 1*/
#else  /* Timer1 */
	/* Set up Timer 1 in 10-bit Fast PWM mode (to reduce amplitude to 1/4 of 8bit PWM) */
	DDRD |= (1 << PD5); /* Set OC1A pin as output */
#if CONFIG_TIMER1_10BIT_PWM  /* 10-bit Fast PWM */
	TCCR1A = (1 << COM1A1)|(1 << WGM10)|(1 << WGM11);
#else /* 8-bit Fast PWM */
	TCCR1A = (1 << COM1A1)|(1 << WGM10);
#endif
	TCCR1B = (1 << WGM12)|0x1;	/* Start Timer1 in Fast PWM mode, Prescaler = 1 */
	OCR1AH = 0;
#endif

}



ISR(TIMER2_COMP_vect)
{
	static uint8_t i = 1;

#if CONFIG_TIMER0_USED
	OCR0 = rx_buf[i++];
#else
#if CONFIG_TIMER1_10BIT_PWM
	OCR1A = rx_buf[i++] + 384;  /* Center 8-bit sample value around half of 10bit range (512) */
#else
	OCR1AL = rx_buf[i++];
#endif
#endif
	if(i > 3) {
		i = 1;
		TCCR2 &= ~0x2;
	}

}
