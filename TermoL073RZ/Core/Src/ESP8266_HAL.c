/*
 * ESP8266_HAL.c
 *
 *  Created on: Apr 14, 2020
 *      Author: Controllerstech
 *
 *  Modified: aggiunta pagina HTML con controllo temperatura,
 *            accensione/spegnimento impianto e spia LED.
 */

#include "UartRingbuffer_multi.h"
#include "ESP8266_HAL.h"
#include "stdio.h"
#include "string.h"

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
  "<!DOCTYPE html>"
  "<html>\n"
  "<head>"
  "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0, user-scalable=no\">\n"
  "<title>CONTROLLO IMPIANTO</title>\n"
  "<style>\n"
  "  @import url('https://fonts.googleapis.com/css2?family=Share+Tech+Mono&family=Exo+2:wght@300;600&display=swap');\n"
  "  *, *::before, *::after { box-sizing: border-box; margin: 0; padding: 0; }\n"
  "  html { font-family: 'Exo 2', sans-serif; background: #0d1117; color: #e0e6f0; }\n"
  "  body { min-height: 100vh; display: flex; flex-direction: column; align-items: center;\n"
  "         justify-content: center; padding: 30px 16px; background:\n"
  "         radial-gradient(ellipse at 20% 30%, #0d2a3a 0%, transparent 60%),\n"
  "         radial-gradient(ellipse at 80% 70%, #1a0d2e 0%, transparent 60%), #0d1117; }\n"
  "  .card { background: rgba(255,255,255,0.04); border: 1px solid rgba(255,255,255,0.09);\n"
  "          border-radius: 16px; padding: 36px 32px; width: 100%; max-width: 400px;\n"
  "          box-shadow: 0 8px 40px rgba(0,0,0,0.5), inset 0 1px 0 rgba(255,255,255,0.07); }\n"
  "  h1 { font-family: 'Share Tech Mono', monospace; font-size: 1.1rem; letter-spacing: 0.18em;\n"
  "       color: #7ecfff; text-transform: uppercase; margin-bottom: 6px; }\n"
  "  .subtitle { font-size: 0.75rem; color: #4a6070; letter-spacing: 0.1em; margin-bottom: 32px; }\n"
  "  .status-row { display: flex; align-items: center; gap: 12px; margin-bottom: 28px;\n"
  "                padding: 14px 18px; background: rgba(0,0,0,0.25); border-radius: 10px;\n"
  "                border: 1px solid rgba(255,255,255,0.06); }\n"
  "  .led { width: 18px; height: 18px; border-radius: 50%; flex-shrink: 0; transition: all 0.4s ease; }\n"
  "  .led-on  { background: #22c55e; box-shadow: 0 0 10px 3px #22c55e88, 0 0 0 3px rgba(34,197,94,0.15); }\n"
  "  .led-off { background: #ef4444; box-shadow: 0 0 10px 3px #ef444488, 0 0 0 3px rgba(239,68,68,0.15); }\n"
  "  .status-text { font-size: 0.85rem; color: #8899aa; }\n"
  "  .status-text strong { color: #e0e6f0; font-weight: 600; }\n"
  "  .section-label { font-size: 0.7rem; letter-spacing: 0.15em; color: #4a6070;\n"
  "                   text-transform: uppercase; margin-bottom: 10px; }\n"
  "  .temp-row { display: flex; align-items: center; gap: 10px; margin-bottom: 28px; }\n"
  "  .temp-display { font-family: 'Share Tech Mono', monospace; font-size: 2.4rem;\n"
  "                  color: #7ecfff; min-width: 80px; text-align: center; line-height: 1; }\n"
  "  .temp-unit { font-size: 1rem; color: #4a6070; align-self: flex-start; margin-top: 6px; }\n"
  "  .temp-controls { display: flex; flex-direction: column; gap: 6px; margin-left: auto; }\n"
  "  .btn-temp { width: 38px; height: 38px; border-radius: 8px; border: 1px solid rgba(126,207,255,0.25);\n"
  "              background: rgba(126,207,255,0.08); color: #7ecfff; font-size: 1.3rem;\n"
  "              cursor: pointer; display: flex; align-items: center; justify-content: center;\n"
  "              transition: background 0.2s, transform 0.1s; text-decoration: none; }\n"
  "  .btn-temp:active { background: rgba(126,207,255,0.2); transform: scale(0.94); }\n"
  "  .btn-power { display: block; width: 100%; padding: 15px; border: none; border-radius: 10px;\n"
  "               font-family: 'Exo 2', sans-serif; font-size: 1rem; font-weight: 600;\n"
  "               letter-spacing: 0.08em; cursor: pointer; text-align: center;\n"
  "               text-decoration: none; transition: all 0.25s ease; }\n"
  "  .btn-on  { background: linear-gradient(135deg, #16a34a, #22c55e);\n"
  "             color: #fff; box-shadow: 0 4px 20px rgba(34,197,94,0.35); }\n"
  "  .btn-on:active  { box-shadow: 0 2px 8px rgba(34,197,94,0.2); transform: translateY(1px); }\n"
  "  .btn-off { background: linear-gradient(135deg, #7f1d1d, #ef4444);\n"
  "             color: #fff; box-shadow: 0 4px 20px rgba(239,68,68,0.35); }\n"
  "  .btn-off:active { box-shadow: 0 2px 8px rgba(239,68,68,0.2); transform: translateY(1px); }\n"
  "  .divider { border: none; border-top: 1px solid rgba(255,255,255,0.07); margin: 24px 0; }\n"
  "  .footer { margin-top: 20px; font-size: 0.7rem; color: #2a3a4a; letter-spacing: 0.08em; }\n"
  "</style>\n"
  "</head>\n"
  "<body>\n"
  "<div class=\"card\">\n"
  "  <h1>ESP8266</h1>\n"
  "  <p class=\"subtitle\">PANNELLO DI CONTROLLO IMPIANTO</p>\n";

/* Spia verde — impianto in funzione */
char *Status_ON =
  "  <div class=\"status-row\">\n"
  "    <div class=\"led led-on\"></div>\n"
  "    <div class=\"status-text\">Impianto: <strong>IN FUNZIONE</strong></div>\n"
  "  </div>\n";

/* Spia rossa — impianto spento */
char *Status_OFF =
  "  <div class=\"status-row\">\n"
  "    <div class=\"led led-off\"></div>\n"
  "    <div class=\"status-text\">Impianto: <strong>SPENTO</strong></div>\n"
  "  </div>\n";

/*
 * Blocco temperatura — il valore %d viene sostituito con set_temperature
 * tramite snprintf() prima di inviare la pagina.
 */
char *Temp_Block_fmt =
  "  <p class=\"section-label\">Temperatura impostata</p>\n"
  "  <div class=\"temp-row\">\n"
  "    <div class=\"temp-display\">%d</div>\n"
  "    <span class=\"temp-unit\">&#176;C</span>\n"
  "    <div class=\"temp-controls\">\n"
  "      <a class=\"btn-temp\" href=\"/temp_up\">&#9650;</a>\n"
  "      <a class=\"btn-temp\" href=\"/temp_down\">&#9660;</a>\n"
  "    </div>\n"
  "  </div>\n"
  "  <hr class=\"divider\">\n";

/* Pulsante SPEGNI (mostrato quando impianto è ON) */
char *Btn_TurnOFF =
  "  <a class=\"btn-power btn-off\" href=\"/impianto_off\">&#9646;&#9646; SPEGNI IMPIANTO</a>\n";

/* Pulsante ACCENDI (mostrato quando impianto è OFF) */
char *Btn_TurnON =
  "  <a class=\"btn-power btn-on\" href=\"/impianto_on\">&#9654; ACCENDI IMPIANTO</a>\n";

char *Terminate =
  "  <p class=\"footer\">ESP8266 &mdash; SISTEMA DI CONTROLLO</p>\n"
  "</div>\n"
  "</body>\n"
  "</html>\n";


/* -----------------------------------------------------------------------
 * ESP_Init
 * ----------------------------------------------------------------------- */
void ESP_Init(char *SSID, char *PASSWD)
{
    char data[80];

    Ringbuf_init();

    Uart_sendstring("AT+RST\r\n", wifi_uart);
    Uart_sendstring("RESETTING.", pc_uart);
    for (int i = 0; i < 5; i++)
    {
        Uart_sendstring(".", pc_uart);
        HAL_Delay(1000);
    }

    Uart_sendstring("AT\r\n", wifi_uart);
    while (!(Wait_for("AT\r\r\n\r\nOK\r\n", wifi_uart)));
    Uart_sendstring("AT---->OK\n\n", pc_uart);

    Uart_sendstring("AT+CWMODE=1\r\n", wifi_uart);
    while (!(Wait_for("AT+CWMODE=1\r\r\n\r\nOK\r\n", wifi_uart)));
    Uart_sendstring("CW MODE---->1\n\n", pc_uart);

    Uart_sendstring("connecting... to the provided AP\n", pc_uart);
    sprintf(data, "AT+CWJAP=\"%s\",\"%s\"\r\n", SSID, PASSWD);
    Uart_sendstring(data, wifi_uart);
    while (!(Wait_for("WIFI GOT IP\r\n\r\nOK\r\n", wifi_uart)));
    sprintf(data, "Connected to,\"%s\"\n\n", SSID);
    Uart_sendstring(data, pc_uart);

    Uart_sendstring("AT+CIFSR\r\n", wifi_uart);
    while (!(Wait_for("CIFSR:STAIP,\"", wifi_uart)));
    while (!(Copy_upto("\"", buffer, wifi_uart)));
    while (!(Wait_for("OK\r\n", wifi_uart)));
    int len = strlen(buffer);
    buffer[len - 1] = '\0';
    sprintf(data, "IP ADDR: %s\n\n", buffer);
    Uart_sendstring(data, pc_uart);

    Uart_sendstring("AT+CIPMUX=1\r\n", wifi_uart);
    while (!(Wait_for("AT+CIPMUX=1\r\r\n\r\nOK\r\n", wifi_uart)));
    Uart_sendstring("CIPMUX---->OK\n\n", pc_uart);

    Uart_sendstring("AT+CIPSERVER=1,80\r\n", wifi_uart);
    while (!(Wait_for("OK\r\n", wifi_uart)));
    Uart_sendstring("CIPSERVER---->OK\n\n", pc_uart);

    Uart_sendstring("Now Connect to the IP ADDRESS\n\n", pc_uart);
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
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_SET);
        Uart_sendstring("IMPIANTO: ON\n", pc_uart);
    }
    else if (strcmp(str, "/impianto_off") == 0)
    {
        impianto_on = 0;
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET);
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
    char buftocopyinto[64] = {0};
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
