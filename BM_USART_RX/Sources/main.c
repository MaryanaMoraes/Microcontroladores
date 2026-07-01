#include <stdint.h>
#include "stm32f1xx.h"

#define CPU_CLK  8000000
#define BaudRate 9600

/* --- Estado global --- */
volatile uint8_t demo_mode  = 0;  /* 0 = normal, 1 = demonstração */
volatile int     brilho     = 0;  /* 0–99                          */
volatile int     direcao    = 1;  /* +1 subindo, -1 descendo       */
volatile int     cor_atual  = 0;  /* 0–6                           */

volatile uint8_t command[5];
volatile uint8_t command_index = 0;

void setup_usart(void);
void setup_pwm(void);
void setup_timer(void);
void handle_command(char *cmd);
void atualizar_cor_demo(void);
void usart_send_char(char c);
void usart_send_string(const char *str);


int main(void) {
    setup_usart();
    setup_pwm();
    setup_timer();

    usart_send_string("STM32 iniciou!\r\n");

    while (1) {
        /* Recepção USART */
        if (USART1->SR & USART_SR_RXNE) {
            uint8_t received = (uint8_t)(USART1->DR & 0xFF);
            usart_send_char(received); /* eco */

            if (received == '\n' || received == '\r') {
                if (command_index > 0) {
                    command[command_index] = '\0';
                    handle_command((char *)command);
                    command_index = 0;
                }
            }
            else if (command_index < (sizeof(command) - 1)) {
                command[command_index++] = received;
            }
        }

        /* Modo demo: polling da flag do TIM3 */
        if (demo_mode) {
            if (TIM3->SR & TIM_SR_UIF) {
                TIM3->SR &= ~TIM_SR_UIF;

                brilho += direcao;

                if (brilho >= 99) {
                    brilho  = 99;
                    direcao = -1;
                }
                if (brilho <= 0) {
                    brilho  = 0;
                    direcao = 1;
                    cor_atual++;
                    if (cor_atual >= 7) cor_atual = 0;
                }

                atualizar_cor_demo();
            }
        }
    }
}


void atualizar_cor_demo(void) {
    switch (cor_atual) {
        case 0: /* Vermelho */
            TIM2->CCR1 = brilho; TIM2->CCR2 = 0;          TIM2->CCR3 = 0;      break;
        case 1: /* Verde */
            TIM2->CCR1 = 0;      TIM2->CCR2 = brilho;     TIM2->CCR3 = 0;      break;
        case 2: /* Azul */
            TIM2->CCR1 = 0;      TIM2->CCR2 = 0;          TIM2->CCR3 = brilho; break;
        case 3: /* Amarelo */
            TIM2->CCR1 = brilho; TIM2->CCR2 = brilho / 2; TIM2->CCR3 = 0;      break;
        case 4: /* Ciano */
            TIM2->CCR1 = 0;      TIM2->CCR2 = brilho;     TIM2->CCR3 = brilho; break;
        case 5: /* Roxo */
            TIM2->CCR1 = brilho; TIM2->CCR2 = 0;          TIM2->CCR3 = brilho; break;
        case 6: /* Branco */
            TIM2->CCR1 = brilho; TIM2->CCR2 = brilho;     TIM2->CCR3 = brilho; break;
    }
}

void handle_command(char *cmd) {

    if (demo_mode) {
        if (cmd[0] == 'd' || cmd[0] == 'D') {
            demo_mode  = 0;
            TIM2->CCR1 = 0;
            TIM2->CCR2 = 0;
            TIM2->CCR3 = 0;
            usart_send_string("Modo demonstracao desativado\r\n");
        }
        /* Qualquer outro comando é ignorado em modo demo */
        return;
    }

    if (cmd[0] == 'r' || cmd[0] == 'R') {
        uint8_t val = (uint8_t)((cmd[1] - '0') * 10 + (cmd[2] - '0'));
        if (val > 99) val = 99;
        TIM2->CCR1 = val;
        usart_send_string("Vermelho: razao ciclica atualizada\r\n");

    } else if (cmd[0] == 'g' || cmd[0] == 'G') {
        uint8_t val = (uint8_t)((cmd[1] - '0') * 10 + (cmd[2] - '0'));
        if (val > 99) val = 99;
        TIM2->CCR2 = val;
        usart_send_string("Verde: razao ciclica atualizada\r\n");

    } else if (cmd[0] == 'b' || cmd[0] == 'B') {
        uint8_t val = (uint8_t)((cmd[1] - '0') * 10 + (cmd[2] - '0'));
        if (val > 99) val = 99;
        TIM2->CCR3 = val;
        usart_send_string("Azul: razao ciclica atualizada\r\n");

    } else if (cmd[0] == 'd' || cmd[0] == 'D') {
        brilho    = 0;
        direcao   = 1;
        cor_atual = 0;
        demo_mode = 1;
        usart_send_string("Modo demonstracao ativado\r\n");
    }
}


void setup_usart(void) {
    /* Habilita clocks: AFIO, GPIOA, USART1 */
    RCC->APB2ENR |= RCC_APB2ENR_AFIOEN
                 |  RCC_APB2ENR_IOPAEN
                 |  RCC_APB2ENR_USART1EN;

    /* Configura PA9 (TX) e PA10 (RX) */
    GPIOA->CRH &= ~(0x00000FF0U);   
    GPIOA->CRH |=  (0x000004B0U);   

    /* BRR = CPU_CLK / BaudRate = 8000000 / 9600 = 833 (0x341) */
    USART1->BRR = CPU_CLK / BaudRate;

    /* Habilita TX, RX e USART */
    USART1->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_UE;
}


void setup_pwm(void) {
   
    RCC->APB2ENR |= RCC_APB2ENR_AFIOEN | RCC_APB2ENR_IOPAEN;
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;

    GPIOA->CRL &= ~(0x00000FFFU);
    GPIOA->CRL |=  (0x00000BBBU);

    TIM2->PSC = 79;   
    TIM2->ARR = 99;  

    // Canal 1 – PA0
    TIM2->CCMR1 |= (6U << TIM_CCMR1_OC1M_Pos) | TIM_CCMR1_OC1PE;
    TIM2->CCER  |= TIM_CCER_CC1E;

    // Canal 2 – PA1
    TIM2->CCMR1 |= (6U << TIM_CCMR1_OC2M_Pos) | TIM_CCMR1_OC2PE;
    TIM2->CCER  |= TIM_CCER_CC2E;

    // Canal 3 – PA2
    TIM2->CCMR2 |= (6U << TIM_CCMR2_OC3M_Pos) | TIM_CCMR2_OC3PE;
    TIM2->CCER  |= TIM_CCER_CC3E;

    TIM2->CCR1 = 0;
    TIM2->CCR2 = 0;
    TIM2->CCR3 = 0;

    TIM2->CR1 |= TIM_CR1_ARPE;

    TIM2->EGR |= TIM_EGR_UG;

    TIM2->CR1 |= TIM_CR1_CEN;
}


void setup_timer(void) {
    RCC->APB1ENR |= RCC_APB1ENR_TIM3EN;

    TIM3->PSC = 1599;
    TIM3->ARR = 49;

    TIM3->CR1 |= TIM_CR1_ARPE;

    TIM3->EGR |= TIM_EGR_UG;

    TIM3->SR &= ~TIM_SR_UIF;

    TIM3->CR1 |= TIM_CR1_CEN;
}


void usart_send_char(char c) {
    while (!(USART1->SR & USART_SR_TXE));
    USART1->DR = (uint8_t)c;
}

void usart_send_string(const char *str) {
    while (*str) usart_send_char(*str++);
}