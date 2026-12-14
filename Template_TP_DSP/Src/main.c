#include "main.h"
#include "mx_init.h"
#include "filter_Coeff.h"
#include "musique.h"

#define AUDIOFREQ_16K 		((uint32_t)16000U)  //AUDIOFREQ_16K = 16 Khz
#define BUFFER_SIZE_INPUT	8000
#define BUFFER_SIZE_OUTPUT	8000
#define BUFFER_SIZE_SINUS 	16000
#define BUFFER_SIZE_AUDIO	16000
#define AMPLITUDE			100
#define SAI_WAIT			100
#define TIME_START			HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, GPIO_PIN_SET)
#define TIME_STOP			HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, GPIO_PIN_RESET)
#define PI					3.141592

extern SAI_HandleTypeDef hsai_BlockA2;
extern SAI_HandleTypeDef hsai_BlockB2;
extern TIM_HandleTypeDef htim3;

int16_t sinusTable[BUFFER_SIZE_SINUS]  = { 0 };
int16_t audioTable[BUFFER_SIZE_SINUS]  = { 0 };
int16_t bufferInputRight[BUFFER_SIZE_INPUT] = { 0 };
int16_t bufferInputLeft[BUFFER_SIZE_INPUT]  = { 0 };
int16_t bufferOutputRight[BUFFER_SIZE_OUTPUT] = { 0 };
int16_t bufferOutputLeft[BUFFER_SIZE_OUTPUT] = { 0 };
int16_t echInputLeft   = 0;
int16_t echInputRight  = 0;
int16_t echOutputRight = 0;
int16_t echOutputLeft  = 0;

// Prototype
void passThrough(void);
void echo_filter(void);
void reverb_filter(void);
uint32_t calculNbEchPeriod(uint32_t frequence);
uint32_t calculNbEchNote(float duree);
void notePlayClassic(uint32_t frequence, float duree);
void musicPlay(struct note musique[TAILLE_MUSIQUE]);
void initSinusTable(void);
void notePlayDDS(uint32_t frequence, float duree);



void passThrough(void){
	/* Reception des échantillons d'entrée */
	HAL_SAI_Receive (&hsai_BlockB2,(uint8_t *)&echInputLeft,1,SAI_WAIT);	// Left
	HAL_SAI_Receive (&hsai_BlockB2,(uint8_t *)&echInputRight,1,SAI_WAIT);	// Right

	/*  Output = Input */
	echOutputLeft = echInputLeft;
	echOutputRight = echInputRight;

	/* Envoi des échantillons de sortie */
	HAL_SAI_Transmit(&hsai_BlockA2,(uint8_t *)&echOutputLeft,1,SAI_WAIT);	// Left
	HAL_SAI_Transmit(&hsai_BlockA2,(uint8_t *)&echOutputRight,1,SAI_WAIT);	// Right
}

void echo_filter(void)
{
	// Declaration variable
	uint16_t gain = 1;
	static uint16_t index =  BUFFER_SIZE_INPUT - 1;

	/* Reception des échantillons d'entrée */
	HAL_SAI_Receive (&hsai_BlockB2,(uint8_t *)&echInputLeft,1,SAI_WAIT);	// Left
	HAL_SAI_Receive (&hsai_BlockB2,(uint8_t *)&echInputRight,1,SAI_WAIT);	// Right

	// Stockage echantillon dans tab
	bufferInputLeft[index] = echInputLeft;
	bufferInputRight[index] = echInputRight;
	echOutputLeft = 0;
	echOutputRight = 0;

	// Calcul du filtre
	echOutputLeft = echInputLeft + gain * bufferInputLeft[(index + 4000) % BUFFER_SIZE_INPUT];
	echOutputRight = echInputRight + gain * bufferInputRight[(index + 4000) % BUFFER_SIZE_INPUT];

	// Veillissement des echantillons
	if (index == 0)
	{
		index = BUFFER_SIZE_INPUT - 1;
	}
	else
	{
		index --;
	}

	/* Envoi des échantillons de sortie */
	HAL_SAI_Transmit(&hsai_BlockA2,(uint8_t *)&echOutputLeft,1,SAI_WAIT);	// Left
	HAL_SAI_Transmit(&hsai_BlockA2,(uint8_t *)&echOutputRight,1,SAI_WAIT);	// Right
}

void reverb_filter(void)
{
	// Declaration variable
	uint16_t gain = 1;
	static uint16_t index =  BUFFER_SIZE_INPUT - 1;

	/* Reception des échantillons d'entrée */
	HAL_SAI_Receive (&hsai_BlockB2,(uint8_t *)&echInputLeft,1,SAI_WAIT);	// Left
	HAL_SAI_Receive (&hsai_BlockB2,(uint8_t *)&echInputRight,1,SAI_WAIT);	// Right

	// Stockage echantillon dans tab
	bufferInputLeft[index] = echInputLeft;
	bufferInputRight[index] = echInputRight;
	echOutputLeft = 0;
	echOutputRight = 0;

	// Calcul du filtre
	echOutputLeft = echInputLeft + gain * bufferOutputLeft[(index + 4000) % BUFFER_SIZE_INPUT];
	echOutputRight = echInputRight + gain * bufferOutputRight[(index + 4000) % BUFFER_SIZE_INPUT];

	// Stockage des sorties
	bufferOutputLeft[index] = echOutputLeft;
	bufferOutputRight[index] = echOutputRight;

	// Veillissement des echantillons
	if (index == 0)
	{
		index = BUFFER_SIZE_INPUT - 1;
	}
	else
	{
		index --;
	}

	/* Envoi des échantillons de sortie */
	HAL_SAI_Transmit(&hsai_BlockA2,(uint8_t *)&echOutputLeft,1,SAI_WAIT);	// Left
	HAL_SAI_Transmit(&hsai_BlockA2,(uint8_t *)&echOutputRight,1,SAI_WAIT);	// Right
}

uint32_t calculNbEchPeriod(uint32_t frequence)
{
    return AUDIOFREQ_16K / frequence;
}

uint32_t calculNbEchNote(float duree)
{
    return (uint32_t)(duree * (float)AUDIOFREQ_16K);
}

void notePlayClassic(uint32_t frequence, float duree)
{
	uint32_t total_echantillons = 0;
	uint32_t ech_par_periode = 0;
	int16_t valeur_sinus = 0;
	double angle = 0;

	// Recuperer nombre ech tot et nombre ech /periode
    total_echantillons = calculNbEchNote(duree);
    ech_par_periode = calculNbEchPeriod(frequence);

    for (uint32_t i = 0; i < total_echantillons; i++)
    {
    	// Calcul du sinus et mesure des temps de calcul
    	TIME_START;
        angle = (2.0 * PI * i) / ech_par_periode;
        valeur_sinus = AMPLITUDE * sin(angle);
    	TIME_STOP;

    	/* Envoi des échantillons de sortie */
    	HAL_SAI_Transmit(&hsai_BlockA2,(uint8_t *)&valeur_sinus,1,SAI_WAIT);	// Left
    	HAL_SAI_Transmit(&hsai_BlockA2,(uint8_t *)&valeur_sinus,1,SAI_WAIT);	// Right
    }
}

void musicPlay(struct note musique[TAILLE_MUSIQUE])
{
	for (uint32_t i = 0; i < TAILLE_MUSIQUE; i++)
	{
		//notePlayClassic(musique[i].freqNote, musique[i].dureeNote);
		notePlayDDS(musique[i].freqNote, musique[i].dureeNote);
	}
}

void initSinusTable(void)
{
	double angle;

	// 16000 valeurs de sinus
	for (uint32_t i = 0; i < BUFFER_SIZE_SINUS; i++)
	{
	   angle = (2.0 * PI * i) / BUFFER_SIZE_SINUS;
	   sinusTable[i] = AMPLITUDE * sin(angle);
	}
}

void notePlayDDS(uint32_t frequence, float duree)
{
	uint32_t i = 0;
	uint32_t ech_tot = (uint32_t)(duree * (float)AUDIOFREQ_16K);

    for (uint32_t index = 0; index < ech_tot; index++)
    {
		HAL_SAI_Transmit(&hsai_BlockA2,(uint8_t *)& sinusTable[i % BUFFER_SIZE_SINUS],1,SAI_WAIT);	// Left
		HAL_SAI_Transmit(&hsai_BlockA2,(uint8_t *)& sinusTable[i % BUFFER_SIZE_SINUS],1,SAI_WAIT);	// Right
    	TIME_START;
		i = i + frequence;
    	TIME_STOP;
	}
}

void notePlayIIR(uint32_t frequence, float duree)
{
	float yn = 0;
	float yn_1 = 0.004112323;
	float yn_2 = 0.008224577;
	float a1 = -1.999983089;
	float a2 = 1;

    while(1)
    {

		yn = -a1*yn_1-a2*yn_2;

		/* Envoi des échantillons de sortie */
		HAL_SAI_Transmit(&hsai_BlockA2,(uint8_t *)&yn,1,SAI_WAIT);	// Left
		HAL_SAI_Transmit(&hsai_BlockA2,(uint8_t *)&yn,1,SAI_WAIT);	// Right
		yn_1 = yn;
		yn_2 = yn_1;
	}
}

int main(void)
{

	SCB_EnableICache();
	SCB_EnableDCache();
	HAL_Init();
	BOARD_Init();
	initSinusTable();
	//musicPlay(musique);

	while(1)
	{
		 //reverb_filter();
		 //notePlayClassic(80, 5.3);
		//notePlayDDS(80, 5);
		notePlayIIR(600, 5);
	}

}

//yn_1 = (float)(2 * PI * frequence)/ (float)AUDIOFREQ_16K;
//yn_2 = (float)(2 * PI * frequence*2)/ (float)AUDIOFREQ_16K;
//a1 = (float)(yn_2/yn_1);
