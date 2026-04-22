/*
 * ESP8266_HAL.c
 *
 *  Created on: Apr 14, 2020
 *      Author: Controllerstech
 *
 *
 */
//PDS Abbiamo modificato tutto questo codice
#include "UartRingbuffer_multi.h"
#include "ESP8266_HAL.h"
#include "stdio.h"
#include "string.h"
#include <stdlib.h>

extern UART_HandleTypeDef huart1;
extern UART_HandleTypeDef huart2;

#define wifi_uart &huart1
#define pc_uart   &huart2

char buffer[20];

/* -----------------------------------------------------------------------
 * VARIABILI DI STATO GLOBALI
 * ----------------------------------------------------------------------- */
static int  impianto_on    = 0;   /* 0 = spento, 1 = in funzione          */
static int  set_temperature = 20; /* temperatura impostata (°C)           */

/* -----------------------------------------------------------------------
 * STRINGHE HTML
 * ----------------------------------------------------------------------- */
char *Basic_inclusion =
  "<!DOCTYPE html><html><head>"
  "<meta name='viewport' content='width=device-width,initial-scale=1'>"
  "<title>Termostato</title></head>"
  "<body style='margin:0;background:#f9fafb;font-family:sans-serif;"
  "display:flex;justify-content:center;padding:24px'>"
  "<div style='width:260px;background:#fff;border:1px solid #e5e7eb;"
  "border-radius:12px;padding:20px'>"
  "<div style='text-align:center;font-size:11px;letter-spacing:3px;color:#9ca3af'>TERMOSTATO</div>"
  "<hr style='border:none;border-top:1px solid #f3f4f6;margin:12px 0'>";

char *Status_ON =
  "<div style='text-align:center;margin-bottom:16px'>"
  "<div style='font-size:11px;color:#9ca3af;letter-spacing:1px;margin-bottom:8px'>IMPIANTO</div>"
  "<a href='/impianto_off' style='background:#22c55e;color:#fff;padding:6px 16px;"
  "border-radius:20px;text-decoration:none;font-size:13px;font-weight:bold;margin-right:8px'>ON</a>"
  "<a href='/impianto_on'  style='background:#f3f4f6;color:#9ca3af;padding:6px 16px;"
  "border-radius:20px;text-decoration:none;font-size:13px'>OFF</a>"
  "</div><hr style='border:none;border-top:1px solid #f3f4f6;margin-bottom:16px'>";

char *Status_OFF =
  "<div style='text-align:center;margin-bottom:16px'>"
  "<div style='font-size:11px;color:#9ca3af;letter-spacing:1px;margin-bottom:8px'>IMPIANTO</div>"
  "<a href='/impianto_off' style='background:#f3f4f6;color:#9ca3af;padding:6px 16px;"
  "border-radius:20px;text-decoration:none;font-size:13px;margin-right:8px'>ON</a>"
  "<a href='/impianto_on'  style='background:#ef4444;color:#fff;padding:6px 16px;"
  "border-radius:20px;text-decoration:none;font-size:13px;font-weight:bold'>OFF</a>"
  "</div><hr style='border:none;border-top:1px solid #f3f4f6;margin-bottom:16px'>";

char *Temp_Block_fmt =
  "<p>SET: <b>%d&deg;C</b>"
  " <a href='/temp_up'>[+]</a>"
  " <a href='/temp_down'>[-]</a></p>";
char *Btn_TurnOFF = "";
char *Btn_TurnON  = "";

char *Terminate = "</div></body></html>";


/* -----------------------------------------------------------------------
 * ESP_Init
 * ----------------------------------------------------------------------- */
void ESP_Init (char *SSID, char *PASSWD)
{
	char data[80];

	Ringbuf_init();

	Uart_sendstring("AT+RST\r\n", wifi_uart);
	Uart_sendstring("RESETTING.", pc_uart);
	for (int i=0; i<5; i++)
	{
		Uart_sendstring(".", pc_uart);
		HAL_Delay(1000);
	}

	/********* AT **********/
	Uart_flush(wifi_uart);
	Uart_sendstring("AT\r\n", wifi_uart);
	while(!(Wait_for("OK\r\n", wifi_uart)));
	Uart_sendstring("AT---->OK\n\n", pc_uart);


	/********* AT+CWMODE=1 **********/
	Uart_flush(wifi_uart);
	Uart_sendstring("AT+CWMODE=1\r\n", wifi_uart);
	while (!(Wait_for("OK\r\n", wifi_uart)));
	Uart_sendstring("CW MODE---->1\n\n", pc_uart);


	/********* AT+CWJAP="SSID","PASSWD" **********/
	Uart_flush(wifi_uart);
	Uart_sendstring("connecting... to the provided AP\n", pc_uart);
	sprintf (data, "AT+CWJAP=\"%s\",\"%s\"\r\n", SSID, PASSWD);
	Uart_sendstring(data, wifi_uart);
	while (!(Wait_for("OK\r\n", wifi_uart)));
	sprintf (data, "Connected to,\"%s\"\n\n", SSID);
	Uart_sendstring(data,pc_uart);


	/********* AT+CIFSR **********/
	Uart_flush(wifi_uart);
	Uart_sendstring("AT+CIFSR\r\n", wifi_uart);
	while (!(Wait_for("CIFSR:STAIP,\"", wifi_uart)));
	while (!(Copy_upto("\"",buffer, wifi_uart)));
	while (!(Wait_for("OK\r\n", wifi_uart)));
	int len = strlen (buffer);
	buffer[len-1] = '\0';
	sprintf (data, "IP ADDR: %s\n\n", buffer);
	Uart_sendstring(data, pc_uart);

	/********* AT+CIPMUX **********/
	Uart_flush(wifi_uart);
	Uart_sendstring("AT+CIPMUX=1\r\n", wifi_uart);
	while (!(Wait_for("OK\r\n", wifi_uart)));
	Uart_sendstring("CIPMUX---->OK\n\n", pc_uart);

	/********* AT+CIPSERVER **********/
	Uart_flush(wifi_uart);
	Uart_sendstring("AT+CIPSERVER=1,80\r\n", wifi_uart);
	while (!(Wait_for("OK\r\n", wifi_uart)));
	Uart_sendstring("CIPSERVER---->OK\n\n", pc_uart);

	Uart_sendstring("Now Connect to the IP ADRESS\n\n", pc_uart);

}

/* -----------------------------------------------------------------------
 * Server_Send
 * ----------------------------------------------------------------------- */
int Server_Send(char *str, int Link_ID)
{
    int  len = strlen(str);
    char data[80];

    sprintf(data, "AT+CIPSEND=%d,%d\r\n", Link_ID, len);
    Uart_sendstring(data, wifi_uart);
    while (!(Wait_for(">", wifi_uart)));
    Uart_sendstring(str, wifi_uart);
    while (!(Wait_for("SEND OK", wifi_uart)));

    sprintf(data, "AT+CIPCLOSE=5\r\n");
    Uart_sendstring(data, wifi_uart);
    while (!(Wait_for("OK\r\n", wifi_uart)));

    return 1;
}


/* -----------------------------------------------------------------------
 * Build_Page  —  assembla la pagina HTML nel buffer datatosend
 *                riflettendo lo stato corrente di impianto e temperatura.
 * ----------------------------------------------------------------------- */
static void Build_Page(char *datatosend, int bufsize)
{
    char temp_block[256];

    /* Blocco temperatura con valore corrente */
    snprintf(temp_block, sizeof(temp_block), Temp_Block_fmt, set_temperature);

    /* Intestazione */
    snprintf(datatosend, bufsize, "%s", Basic_inclusion);

    /* Spia stato */
    strncat(datatosend, impianto_on ? Status_ON : Status_OFF,
            bufsize - strlen(datatosend) - 1);

    /* Blocco temperatura */
    strncat(datatosend, temp_block,
            bufsize - strlen(datatosend) - 1);

    /* Pulsante accendi/spegni */
    strncat(datatosend, impianto_on ? Btn_TurnOFF : Btn_TurnON,
            bufsize - strlen(datatosend) - 1);

    /* Chiusura pagina */
    strncat(datatosend, Terminate,
            bufsize - strlen(datatosend) - 1);
}


/* -----------------------------------------------------------------------
 * Server_Handle  —  gestisce ogni URL e invia la risposta HTML.
 * ----------------------------------------------------------------------- */
void Server_Handle(char *str, int Link_ID)
{
    /* Buffer abbastanza grande da contenere l'intera pagina HTML.
     * Aumentare se Basic_inclusion dovesse crescere ulteriormente. */
    static char datatosend[4096];

    if (strcmp(str, "/impianto_on") == 0)
    {
        impianto_on = 1;
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, GPIO_PIN_SET);
        Uart_sendstring("IMPIANTO: ON\n", pc_uart);
    }
    else if (strcmp(str, "/impianto_off") == 0)
    {
        impianto_on = 0;
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, GPIO_PIN_RESET);
        Uart_sendstring("IMPIANTO: OFF\n", pc_uart);
    }
    else if (strcmp(str, "/temp_up") == 0)
    {
        if (set_temperature < 35) set_temperature++;
        char msg[32];
        sprintf(msg, "TEMP SET: %d C\n", set_temperature);
        Uart_sendstring(msg, pc_uart);
    }
    else if (strcmp(str, "/temp_down") == 0)
    {
        if (set_temperature > 5) set_temperature--;
        char msg[32];
        sprintf(msg, "TEMP SET: %d C\n", set_temperature);
        Uart_sendstring(msg, pc_uart);
    }
    /* "/" oppure qualsiasi altro URL: mostra semplicemente la pagina */

    /* Costruisce e invia la pagina aggiornata */
    Build_Page(datatosend, sizeof(datatosend));
    Server_Send(datatosend, Link_ID);
}


/* -----------------------------------------------------------------------
 * Server_Start  —  attende una richiesta HTTP e la smista.
 * ----------------------------------------------------------------------- */
void Server_Start(void)
{
    char buftocopyinto[100] = {0};
    char Link_ID;

    while (!(Get_after("+IPD,", 1, &Link_ID, wifi_uart)));
    Link_ID -= 48;

    while (!(Copy_upto(" HTTP/1.1", buftocopyinto, wifi_uart)));

    if      (Look_for("/impianto_on",  buftocopyinto) == 1)
        Server_Handle("/impianto_on",  Link_ID);

    else if (Look_for("/impianto_off", buftocopyinto) == 1)
        Server_Handle("/impianto_off", Link_ID);

    else if (Look_for("/temp_up",      buftocopyinto) == 1)
        Server_Handle("/temp_up",      Link_ID);

    else if (Look_for("/temp_down",    buftocopyinto) == 1)
        Server_Handle("/temp_down",    Link_ID);

    else if (Look_for("/favicon.ico",  buftocopyinto) == 1)
        ; /* ignora */

    else
        Server_Handle("/", Link_ID);  /* root → pagina con stato corrente */
}
