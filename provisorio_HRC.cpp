#include "mbed.h"
#include "nRF24L01P.h"

BufferedSerial pc(USBTX, USBRX); // USBTX and USBRX are default pins for serial communication

nRF24L01P my_nrf24l01p(PTD2, PTD3, PTC5, PTD0, PTD5, PTA13);    // mosi, miso, sck, csn, ce, irq
//cria um objeto nrf24l01p com os pinos acima

DigitalOut myled1(LED1);
DigitalOut myled2(LED2);
//objetos com as funções de ligar os leds

DigitalOut IN1(PTB0);
DigitalOut IN2(PTB1);
//objetos com as funções de controlar o motor 1
DigitalOut IN3(PTB2);
DigitalOut IN4(PTB3);
//objetos com as funções de controlar o motor 2

PwmOut pwm1(PTC1); // TPM0_CH0
PwmOut pwm2(PTC2); // TPM0_CH1

void controlarMotor(DigitalOut &in1, DigitalOut &in2, bool ligar, bool frente) {
    if (!ligar) {
        in1 = 0;
        in2 = 0;  // parado
    } else {
        if (frente) {
            in1 = 1;
            in2 = 0;
        } else {
            in1 = 0;
            in2 = 1;
        }
    }
}

DigitalOut trig(PTB8);
DigitalIn echo(PTB9);
Timer timer;

float medir_distancia_cm() {
    trig = 0;
    wait_us(2);

    trig = 1;
    wait_us(10);
    trig = 0;

    int timeout = 30000; // ~30ms = 5m alcance
    while (!echo && timeout-- > 0) wait_us(1);

    timer.reset();
    timer.start();
    while (echo) {
        if (timer.read_us() > 30000) {
            timer.stop();
            return -1.0f; // timeout
        }
    }
    timer.stop();

    float duracao_us = timer.read_us();
    return duracao_us / 58.0f; // distância em cm
}

InterruptIn encoder(PTA1);

// Variável global para contar pulsos (volatile é importante)
volatile int pulse_count = 0;

// Função chamada a cada pulso do encoder
// Configurações da roda
const float R = 3.3f;          // raio da roda em cm
const int N = 640;              // nº de pulsos por volta (se contar só subida)
const float DIST_POR_PULSO = (3.141592f * R) / N;

void conta_pulso() {
    pulse_count++;
}

int main() {
	pwm1.period_ms(1); // 1 ms -> 1 kHz
	pwm2.period_ms(1);
		
    #define TRANSFER_SIZE 8 //Define que a transferência será feita em grupos de 4 bytes

    char buffer[100]; //declara um vetor de caracteres de 100 posições

    char txData[TRANSFER_SIZE] = {0}, rxData[TRANSFER_SIZE] = {0}; //cria um vetor para transmissão e outro para recepção, ambos com tamanho 4 e inicializados com 0s
    
    int txDataCnt = 0;
    int rxDataCnt = 0;
    //cria contadores para recepção e transmissão, que acompanham as quanitades de caracteres enviados ou recebidos

    my_nrf24l01p.powerUp(); //liga o nrf24l01p

    my_nrf24l01p.setTransferSize(TRANSFER_SIZE); //Define que cada pacote terá 4 bytes
    my_nrf24l01p.setReceiveMode(); //Coloca o módulo em modo de recepção.
    my_nrf24l01p.enable(); //ativa enable
	
	//Encoder/////////////////////////////////////////////////////////////////////
    encoder.rise(&conta_pulso);
	const int intervalo_ms = 500;
	int pulsos;
	float distancia = 0;
	
	int alvoX = 0, alvoY = 0;

    while (1) {

		pwm1.write(0.52f); // 25% duty cycle
        pwm2.write(0.45f); // 75% duty cycle

		if (my_nrf24l01p.readable()) { //se a antena recebeu algo
            rxDataCnt = my_nrf24l01p.read(NRF24L01P_PIPE_P0, rxData, sizeof(rxData)); 
            //int read(int pipe, char *buffer, int maxLength);

            //NRF24L01P_PIPE_P0 define que o pipe(canal lógico) P0 do módulo vai ser utilizado na recepção
            //rxData(array de tamanho 4) é o buffer que receberá os 4 bytes
            //sizeof(rxData) determina que o tamanho do dado recebido será de 4 bytes

            myled2 = !myled2; //inverte estado do led
			
			if (rxDataCnt >= 8) {
                // converte "+123-456" em (0123,-456)
                char xStr[5] = {rxData[0], rxData[1],rxData[2],rxData[3], '\0'};
                char yStr[5] = {rxData[4], rxData[5],rxData[6],rxData[7], '\0'};

                alvoX = atoi(xStr);
                alvoY = atoi(yStr);
				my_nrf24l01p.write(NRF24L01P_PIPE_P0, rxData, sizeof(rxData));
				
				if(alvoY >= 0){
					if(alvoX > 0){
						controlarMotor(IN1, IN2, true, true); //virar direita
						controlarMotor(IN3, IN4, true, true);
						ThisThread::sleep_for(1060ms);
					}
					else if (alvoX < 0){
						controlarMotor(IN1, IN2, true, false); //virar esquerda
						controlarMotor(IN3, IN4, true, false);
						ThisThread::sleep_for(960ms);
					}
					controlarMotor(IN1, IN2, false, false);//desligar
					controlarMotor(IN3, IN4, false, false);
					ThisThread::sleep_for(1s);
					
					//Virou
					__disable_irq();
					pulse_count = 0;
					pulsos = 0;
					__enable_irq();
					ThisThread::sleep_for(1s);
					distancia = 0;
				
					while(distancia <= abs(alvoX)){
						controlarMotor(IN1, IN2, true, false); //andar reto
						controlarMotor(IN3, IN4, true, true);
						__disable_irq();
						pulsos = pulse_count;
						__enable_irq();
						distancia = pulsos * DIST_POR_PULSO;
						//////////////////////////////////////////////////////////////////////////////////////////////////
						float dist = medir_distancia_cm();
						if(dist <= 10){ //se detectar obstáculo
							my_nrf24l01p.write(NRF24L01P_PIPE_P0, "Bateu!!!", 8);
							int distancia_atual = distancia;
							
							controlarMotor(IN1, IN2, false, false);//desligar
							controlarMotor(IN3, IN4, false, false);
							ThisThread::sleep_for(1s);
							
							if(alvoX > 0){
								controlarMotor(IN1, IN2, true, true); //virar direita
								controlarMotor(IN3, IN4, true, true);
								ThisThread::sleep_for(1060ms);

							}
							else if(alvoX < 0){
								controlarMotor(IN1, IN2, true, false); //virar esquerda
								controlarMotor(IN3, IN4, true, false);
								ThisThread::sleep_for(960ms);
							}
							
							controlarMotor(IN1, IN2, false, false);//desligar
							controlarMotor(IN3, IN4, false, false);
							ThisThread::sleep_for(1s);
							
							__disable_irq();
							pulse_count = 0;
							pulsos = 0;
							__enable_irq();
							ThisThread::sleep_for(1s);
							distancia = 0;
							
							while(distancia <= 50){
								controlarMotor(IN1, IN2, true, false); //andar reto
								controlarMotor(IN3, IN4, true, true);
								__disable_irq();
								pulsos = pulse_count;
								__enable_irq();
								distancia = pulsos * DIST_POR_PULSO;
							}
							controlarMotor(IN1, IN2, false, false);//desligar
							controlarMotor(IN3, IN4, false, false);
							ThisThread::sleep_for(1s);
							
							if(alvoX < 0){
								controlarMotor(IN1, IN2, true, true); //virar direita
								controlarMotor(IN3, IN4, true, true);
								ThisThread::sleep_for(1060ms);
							}
							else if(alvoX > 0){
								controlarMotor(IN1, IN2, true, false); //virar esquerda
								controlarMotor(IN3, IN4, true, false);
								ThisThread::sleep_for(960ms);
							}
							
							controlarMotor(IN1, IN2, false, false);//desligar
							controlarMotor(IN3, IN4, false, false);
							ThisThread::sleep_for(1s);
							
							__disable_irq();
							pulse_count = 0;
							pulsos = 0;
							__enable_irq();
							ThisThread::sleep_for(1s);
							distancia = 0;
							
							while(distancia <= (abs(alvoX) - distancia_atual)){
								controlarMotor(IN1, IN2, true, false); //andar reto
								controlarMotor(IN3, IN4, true, true);
								__disable_irq();
								pulsos = pulse_count;
								__enable_irq();
								distancia = pulsos * DIST_POR_PULSO;
							}

							break;
							alvoY += 50;
						}
						/////////////////////////////////////////////////////////////////////////////////////////////////////					
					}
					distancia = 0;

					controlarMotor(IN1, IN2, false, false);//desligar
					controlarMotor(IN3, IN4, false, false);
					ThisThread::sleep_for(1s);
					
					if(alvoX > 0){
						controlarMotor(IN1, IN2, true, false); //virar esquerda
						controlarMotor(IN3, IN4, true, false);
						ThisThread::sleep_for(960ms);
					}
			
					else if(alvoX < 0){					
						controlarMotor(IN1, IN2, true, true); //virar direita
						controlarMotor(IN3, IN4, true, true);
						ThisThread::sleep_for(1060ms);
					}
					controlarMotor(IN1, IN2, false, false);//desligar
					controlarMotor(IN3, IN4, false, false);
					ThisThread::sleep_for(1s);
					
					__disable_irq();
					pulse_count = 0;
					pulsos = 0;
					__enable_irq();
					ThisThread::sleep_for(1s);
					distancia = 0;
				
					while(distancia <= abs(alvoY)){
						controlarMotor(IN1, IN2, true, false); //andar reto
						controlarMotor(IN3, IN4, true, true);
						__disable_irq();
						pulsos = pulse_count;
						__enable_irq();
						distancia = pulsos * DIST_POR_PULSO;		
						////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
						float dist = medir_distancia_cm();
						if(dist <= 10){ //se detectar obstáculo
							my_nrf24l01p.write(NRF24L01P_PIPE_P0, "Bateu!!!", 8);
							int distancia_atual = distancia;
							
							controlarMotor(IN1, IN2, false, false);//desligar
							controlarMotor(IN3, IN4, false, false);
							ThisThread::sleep_for(1s);
							controlarMotor(IN1, IN2, true, true); //virar direita
							controlarMotor(IN3, IN4, true, true);
							ThisThread::sleep_for(1060ms);
							controlarMotor(IN1, IN2, false, false);//desligar
							controlarMotor(IN3, IN4, false, false);
							ThisThread::sleep_for(1s);
							
							__disable_irq();
							pulse_count = 0;
							pulsos = 0;
							__enable_irq();
							ThisThread::sleep_for(1s);
							distancia = 0;
							
							while(distancia <= 30){
								controlarMotor(IN1, IN2, true, false); //andar reto
								controlarMotor(IN3, IN4, true, true);
								__disable_irq();
								pulsos = pulse_count;
								__enable_irq();
								distancia = pulsos * DIST_POR_PULSO;
							}
							controlarMotor(IN1, IN2, false, false);//desligar
							controlarMotor(IN3, IN4, false, false);
							ThisThread::sleep_for(1s);
							
							controlarMotor(IN1, IN2, true, false); //virar esquerda
							controlarMotor(IN3, IN4, true, false);
							ThisThread::sleep_for(960ms);
							controlarMotor(IN1, IN2, false, false);//desligar
							controlarMotor(IN3, IN4, false, false);
							ThisThread::sleep_for(1s);
							
							__disable_irq();
							pulse_count = 0;
							pulsos = 0;
							__enable_irq();
							ThisThread::sleep_for(1s);
							distancia = 0;
							
							while(distancia <= abs(alvoY) - distancia_atual){
								controlarMotor(IN1, IN2, true, false); //andar reto
								controlarMotor(IN3, IN4, true, true);
								__disable_irq();
								pulsos = pulse_count;
								__enable_irq();
								distancia = pulsos * DIST_POR_PULSO;
							}
							controlarMotor(IN1, IN2, false, false);//desligar
							controlarMotor(IN3, IN4, false, false);
							ThisThread::sleep_for(1s);
							controlarMotor(IN1, IN2, true, false); //virar esquerda
							controlarMotor(IN3, IN4, true, false);
							ThisThread::sleep_for(960ms);
							controlarMotor(IN1, IN2, false, false);//desligar
							controlarMotor(IN3, IN4, false, false);
							ThisThread::sleep_for(1s);
							
							__disable_irq();
							pulse_count = 0;
							pulsos = 0;
							__enable_irq();
							ThisThread::sleep_for(1s);
							distancia = 0;
							
							while(distancia <= 30){
								controlarMotor(IN1, IN2, true, false); //andar reto
								controlarMotor(IN3, IN4, true, true);
								__disable_irq();
								pulsos = pulse_count;
								__enable_irq();
								distancia = pulsos * DIST_POR_PULSO;
							}
							break;
						} 
						////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
					}
					controlarMotor(IN1, IN2, false, false);//desligar
					controlarMotor(IN3, IN4, false, false);
					ThisThread::sleep_for(1s);
				}
		
				else if(alvoY < 0){
					controlarMotor(IN1, IN2, true, false); //Inverter
					controlarMotor(IN3, IN4, true, false);
					ThisThread::sleep_for(1780ms);
					controlarMotor(IN1, IN2, false, false);//desligar
					controlarMotor(IN3, IN4, false, false);
					ThisThread::sleep_for(1s);
	
					if(alvoX < 0){
						controlarMotor(IN1, IN2, true, true); //virar direita
						controlarMotor(IN3, IN4, true, true);
						ThisThread::sleep_for(1060ms);
					}
					
					else if(alvoX > 0){
						controlarMotor(IN1, IN2, true, false); //virar esquerda
						controlarMotor(IN3, IN4, true, false);
						ThisThread::sleep_for(960ms);
					}
					controlarMotor(IN1, IN2, false, false);//desligar
					controlarMotor(IN3, IN4, false, false);
					ThisThread::sleep_for(1s);
					
					//Virou
					__disable_irq();
					pulse_count = 0;
					pulsos = 0;
					__enable_irq();
					ThisThread::sleep_for(1s);
					distancia = 0;
				
					while(distancia <= abs(alvoX)){
						controlarMotor(IN1, IN2, true, false); //andar reto
						controlarMotor(IN3, IN4, true, true);
						__disable_irq();
						pulsos = pulse_count;
						__enable_irq();
						distancia = pulsos * DIST_POR_PULSO;	
						//////////////////////////////////
						float dist = medir_distancia_cm();
						if(dist <= 10){ //se detectar obstáculo
							my_nrf24l01p.write(NRF24L01P_PIPE_P0, "Bateu!!!", 8);
							int distancia_atual = distancia;
							
							controlarMotor(IN1, IN2, false, false);//desligar
							controlarMotor(IN3, IN4, false, false);
							ThisThread::sleep_for(1s);
							
							if(alvoX < 0){
								controlarMotor(IN1, IN2, true, true); //virar direita
								controlarMotor(IN3, IN4, true, true);
								ThisThread::sleep_for(1060ms);
							}
							else if(alvoX > 0){
								controlarMotor(IN1, IN2, true, false); //virar esquerda
								controlarMotor(IN3, IN4, true, false);
								ThisThread::sleep_for(960ms);
							}
							controlarMotor(IN1, IN2, false, false);//desligar
							controlarMotor(IN3, IN4, false, false);
							ThisThread::sleep_for(1s);
							
							__disable_irq();
							pulse_count = 0;
							pulsos = 0;
							__enable_irq();
							ThisThread::sleep_for(1s);
							distancia = 0;
							
							while(distancia <= 50){
								controlarMotor(IN1, IN2, true, false); //andar reto
								controlarMotor(IN3, IN4, true, true);
								__disable_irq();
								pulsos = pulse_count;
								__enable_irq();
								distancia = pulsos * DIST_POR_PULSO;
							}
							controlarMotor(IN1, IN2, false, false);//desligar
							controlarMotor(IN3, IN4, false, false);
							ThisThread::sleep_for(1s);
							
							if(alvoX > 0){
								controlarMotor(IN1, IN2, true, true); //virar direita
								controlarMotor(IN3, IN4, true, true);
								ThisThread::sleep_for(1060ms);
							}
							else if(alvoX < 0){
								controlarMotor(IN1, IN2, true, false); //virar esquerda
								controlarMotor(IN3, IN4, true, false);
								ThisThread::sleep_for(960ms);
							}
							controlarMotor(IN1, IN2, false, false);//desligar
							controlarMotor(IN3, IN4, false, false);
							ThisThread::sleep_for(1s);

							__disable_irq();
							pulse_count = 0;
							pulsos = 0;
							__enable_irq();
							ThisThread::sleep_for(1s);
							distancia = 0;
							
							while(distancia <= (abs(alvoX) - distancia_atual)){
								controlarMotor(IN1, IN2, true, false); //andar reto
								controlarMotor(IN3, IN4, true, true);
								__disable_irq();
								pulsos = pulse_count;
								__enable_irq();
								distancia = pulsos * DIST_POR_PULSO;
							}

							break;
							alvoY += 50;
						}
						//////////////////////////////////			
					}
					distancia = 0;

					controlarMotor(IN1, IN2, false, false);//desligar
					controlarMotor(IN3, IN4, false, false);
					ThisThread::sleep_for(1s);	
					
					if(alvoX < 0){
						controlarMotor(IN1, IN2, true, false); //virar esquerda
						controlarMotor(IN3, IN4, true, false);
						ThisThread::sleep_for(960ms);
					}
					
					else if(alvoX > 0){
						controlarMotor(IN1, IN2, true, true); //virar direita
						controlarMotor(IN3, IN4, true, true);
						ThisThread::sleep_for(1060ms);
					}
					controlarMotor(IN1, IN2, false, false);//desligar
					controlarMotor(IN3, IN4, false, false);
					ThisThread::sleep_for(1s);
						
					__disable_irq();
					pulse_count = 0;
					pulsos = 0;
					__enable_irq();
					ThisThread::sleep_for(1s);
					distancia = 0;
					
					while(distancia <= abs(alvoY)){
						controlarMotor(IN1, IN2, true, false); //andar reto
						controlarMotor(IN3, IN4, true, true);
						__disable_irq();
						pulsos = pulse_count;
						__enable_irq();
						distancia = pulsos * DIST_POR_PULSO;
						////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
						float dist = medir_distancia_cm();
						if(dist <= 10){ //se detectar obstáculo
							my_nrf24l01p.write(NRF24L01P_PIPE_P0, "Bateu!!!", 8);
							int distancia_atual = distancia;
							
							controlarMotor(IN1, IN2, false, false);//desligar
							controlarMotor(IN3, IN4, false, false);
							ThisThread::sleep_for(1s);
							controlarMotor(IN1, IN2, true, true); //virar direita
							controlarMotor(IN3, IN4, true, true);
							ThisThread::sleep_for(1060ms);
							controlarMotor(IN1, IN2, false, false);//desligar
							controlarMotor(IN3, IN4, false, false);
							ThisThread::sleep_for(1s);
							
							__disable_irq();
							pulse_count = 0;
							pulsos = 0;
							__enable_irq();
							ThisThread::sleep_for(1s);
							distancia = 0;
							
							while(distancia <= 30){
								controlarMotor(IN1, IN2, true, false); //andar reto
								controlarMotor(IN3, IN4, true, true);
								__disable_irq();
								pulsos = pulse_count;
								__enable_irq();
								distancia = pulsos * DIST_POR_PULSO;
							}
							controlarMotor(IN1, IN2, false, false);//desligar
							controlarMotor(IN3, IN4, false, false);
							ThisThread::sleep_for(1s);
							
							controlarMotor(IN1, IN2, true, false); //virar esquerda
							controlarMotor(IN3, IN4, true, false);
							ThisThread::sleep_for(960ms);
							controlarMotor(IN1, IN2, false, false);//desligar
							controlarMotor(IN3, IN4, false, false);
							ThisThread::sleep_for(1s);
							
							__disable_irq();
							pulse_count = 0;
							pulsos = 0;
							__enable_irq();
							ThisThread::sleep_for(1s);
							distancia = 0;
							
							while(distancia <= abs(alvoY) - distancia_atual){
								controlarMotor(IN1, IN2, true, false); //andar reto
								controlarMotor(IN3, IN4, true, true);
								__disable_irq();
								pulsos = pulse_count;
								__enable_irq();
								distancia = pulsos * DIST_POR_PULSO;
							}
							controlarMotor(IN1, IN2, false, false);//desligar
							controlarMotor(IN3, IN4, false, false);
							ThisThread::sleep_for(1s);
							controlarMotor(IN1, IN2, true, false); //virar esquerda
							controlarMotor(IN3, IN4, true, false);
							ThisThread::sleep_for(960ms);
							controlarMotor(IN1, IN2, false, false);//desligar
							controlarMotor(IN3, IN4, false, false);
							ThisThread::sleep_for(1s);
							
							__disable_irq();
							pulse_count = 0;
							pulsos = 0;
							__enable_irq();
							ThisThread::sleep_for(1s);
							distancia = 0;
							
							while(distancia <= 30){
								controlarMotor(IN1, IN2, true, false); //andar reto
								controlarMotor(IN3, IN4, true, true);
								__disable_irq();
								pulsos = pulse_count;
								__enable_irq();
								distancia = pulsos * DIST_POR_PULSO;
							}
							break;
						} 
						////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
					}
					controlarMotor(IN1, IN2, false, false);//desligar
					controlarMotor(IN3, IN4, false, false);
					ThisThread::sleep_for(1s);
				}
				my_nrf24l01p.write(NRF24L01P_PIPE_P0, "Atingido", 8);
			}
        }
	}
}