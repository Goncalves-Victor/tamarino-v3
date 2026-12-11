// ============================================================
//  TAMARINO v3  -  ESP32-C3 Mini + OLED SSD1306 + TTP223
//                  + 2 botoes + buzzer
//  Dois programas em um: TAMARINO (bichinho) e OLHOS DE ROBO
// ============================================================
//  Bibliotecas (Gerenciador de Bibliotecas):
//    - Adafruit SSD1306
//    - Adafruit GFX Library
//
//  Arquivos: esta pasta deve se chamar "tamarino_v3" e conter
//            tamarino_v3.ino + escolha.ino + olhos.ino
//            + egg_frames.h + galeria.h + tv_frames.h
//
//  Ligacoes (altere os #define abaixo se precisar):
//    OLED    VCC -> 3V3 | GND -> GND | SDA -> GPIO 5 | SCL -> GPIO 6
//    TTP223  VCC -> 3V3 | GND -> GND | I/O -> GPIO 4
//    Botao A  um lado -> GPIO 0  | outro lado -> GND   (usa pull-up interno)
//    Botao B  um lado -> GPIO 1  | outro lado -> GND   (usa pull-up interno)
//    Buzzer PASSIVO  (+) -> GPIO 3 | (-) -> GND
//       (buzzer ATIVO so faz "bip" fixo: nao toca musica)
//
//  COMO USAR
//   AO LIGAR: tela de escolha.  A = TAMARINO   |   B = OLHOS DE ROBO
//   Para voltar a tela de escolha (em qualquer programa): segurar A + B por 2 s.
//   O SOM FICA SEMPRE LIGADO.
//
//  ===== TAMARINO =====
//   Ao escolher: o ovo choca (aperte A ou B para pular a animacao).
//   TELA INICIAL
//     Touch (segurar)    -> CARINHO (coracoes)
//     Touch 1/2/3+ toques-> susto / brincar / cocegas
//     Botao A            -> abre o MENU
//     Botao B            -> atalho: ALIMENTAR
//   MENU (COMER | BANHO | TV | JOGOS | GALERIA | DORMIR | FESTA)
//     A (toque curto)    -> proximo item
//     B                  -> escolhe
//     A (segurar)        -> volta
//   COMER:   A troca o alimento (9 opcoes), B oferece, A (segurar) volta
//   BANHO:   esfregue o sensor TOUCH = espuma | B = enxaguar | A (segurar) = sair
//   TV:      B troca de canal | A (segurar) = sair
//   DORMIR:  apaga a luz, toca uma cantiga de ninar e ele dorme.
//            Para acordar: toque no sensor ou aperte A/B.
//   JOGOS (A troca, B escolhe, A segurar volta):
//     PONG    A sobe, B desce, toque = pausa (na pausa: B sai)
//     FLAPPY  B ou TOQUE = bater asas
//     GENIUS  repita a sequencia: A = esquerda, TOQUE = meio, B = direita
//     PEGA    A = esquerda, B = direita: pegue a comida, fuja das bombas
//     PULA    B, A ou TOQUE = pular os obstaculos
//     COBRA   A = vira a esquerda, B = vira a direita, coma sem bater em voce
//     (nos jogos, segurar A + B por 1 s volta ao menu de jogos)
//   GALERIA: A = anterior, B = proximo | TOQUE = passar sozinho | A (segurar) = sair
//   FESTA:   B ou A (segurar) encerra. Tocar no sensor solta confete
//
//  ===== OLHOS DE ROBO =====
//   Os olhos piscam, olham em volta e dormem sozinhos se ninguem mexer.
//   A / B (toque curto)  -> emocao anterior / proxima
//   B (segurar)          -> alterna MODO EMOCAO <-> MODO OLHAR
//                           (no modo olhar: A = olha p/ esquerda, B = p/ direita)
//   TOUCH  1 toque = susto | 2 toques = risada | 3+ = tonto e depois bravo
//          segurar = carinho (ronrona e fica apaixonado)
//          com o robo dormindo, qualquer toque ou botao acorda
// ============================================================

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <math.h>
#include <Preferences.h>
#include "egg_frames.h"
#include "galeria.h"      // desenhos das criancas
#include "tv_frames.h"     // desenho animado da TV

// ---------------- CONFIGURACAO ----------------
#define PIN_TOUCH   4
#define PIN_BTN_A   0
#define PIN_BTN_B   1
#define PIN_BUZZER  3
#define PIN_SDA     5
#define PIN_SCL     6
#define OLED_W      128
#define OLED_H      64
#define OLED_ADDR   0x3C
#define TOUCH_ATIVO HIGH      // use LOW se o seu TTP223 for "active low"
#define BZ_CANAL    0         // canal LEDC (so usado no core ESP32 2.x)

#define POS_X 10              // posicao do bichinho na tela inicial
#define POS_Y 4

const uint16_t HOLD_MS        = 500;    // tempo para virar "carinho"
const uint16_t JANELA_TAP_MS  = 350;    // janela para contar toques seguidos
const uint16_t DEBOUNCE_MS    = 30;
const uint16_t BTN_DEBOUNCE   = 25;
const uint16_t BTN_LONGO_MS   = 600;
const uint32_t SONO_APOS_MS   = 45000;  // inatividade ate dormir
const uint32_t MENU_TIMEOUT   = 15000;  // menu fecha sozinho
const float    DECAI_FELIZ    = 0.2f;   // felicidade perdida por segundo
const float    DECAI_FOME     = 0.3f;   // saciedade perdida por segundo
const float    GANHO_CARINHO  = 14.0f;  // felicidade ganha por segundo de carinho
const float    LIMITE_CHEIO   = 140.0f; // acima disso ele recusa comida (100 = barriga cheia, 100+ = barrigao)
const float    SACI_MAX       = 150.0f; // maximo de saciedade (barriga enorme)
const float    DIGESTAO       = 1.0f;   // saciedade extra perdida por segundo acima de 100
const float    LIMITE_FOME    = 25.0f;  // abaixo disso ele pede comida
const uint16_t FRAME_MS       = 40;     // ~25 quadros por segundo

#define OLHO_E 37
#define OLHO_D 60

Adafruit_SSD1306 display(OLED_W, OLED_H, &Wire, -1);

// ---------------- CORPO (seu desenho, em linhas {y, x0, x1}) ----------------
const uint8_t CORPO[][3] PROGMEM = {
  {0,33,39},{0,67,72},
  {1,32,32},{1,39,39},{1,73,73},
  {2,31,31},{2,39,39},{2,74,74},
  {3,31,31},{3,39,39},{3,74,74},
  {4,31,31},{4,39,39},{4,74,74},
  {5,31,31},{5,39,39},{5,44,61},{5,74,74},
  {6,31,31},{6,39,43},{6,62,65},{6,74,74},
  {7,31,31},{7,39,39},{7,66,67},{7,74,74},
  {8,32,32},{8,38,38},{8,67,67},{8,73,73},
  {9,33,33},{9,37,37},{9,68,68},{9,72,72},
  {10,34,36},{10,69,71},
  {11,34,34},{11,71,71},
  {12,34,34},{12,71,71},
  {13,34,34},{13,71,71},
  {14,34,34},{14,71,71},
  {15,34,34},{15,71,71},
  {16,33,33},{16,72,72},
  {17,32,32},{17,73,73},
  {18,32,32},{18,73,73},
  {19,32,32},{19,73,73},
  {20,32,32},{20,73,73},
  {21,32,32},{21,73,73},
  {22,32,32},{22,73,73},
  {23,32,32},{23,73,73},
  {24,32,32},{24,73,73},
  {25,32,32},{25,73,73},
  {26,32,32},{26,73,73},
  {27,31,31},{27,74,74},
  {28,30,30},{28,75,75},
  {29,30,30},{29,75,75},
  {30,30,30},{30,75,75},
  {31,30,30},{31,75,75},
  {32,30,30},{32,75,75},
  {33,30,30},{33,75,75},
  {34,30,30},{34,75,75},
  {35,30,30},{35,75,75},
  {36,31,31},{36,74,74},
  {37,32,32},{37,73,73},
  {38,33,33},{38,72,72},
  {39,34,34},{39,71,71},
  {40,35,37},{40,68,70},{40,77,77},
  {41,37,37},{41,68,68},{41,76,77},
  {42,37,41},{42,64,68},{42,75,75},{42,77,77},
  {43,37,37},{43,68,68},{43,74,74},{43,77,77},
  {44,37,37},{44,68,68},{44,73,73},{44,77,77},
  {45,37,37},{45,68,68},{45,73,73},{45,77,77},
  {46,37,37},{46,68,68},{46,73,73},{46,77,77},
  {47,36,36},{47,69,69},{47,73,73},{47,76,76},
  {48,35,35},{48,70,72},{48,75,75},
  {49,35,35},{49,70,70},{49,75,75},
  {50,35,35},{50,70,70},{50,75,75},
  {51,35,35},{51,50,50},{51,57,57},{51,70,70},{51,75,75},
  {52,35,35},{52,50,50},{52,57,57},{52,70,70},{52,74,74},
  {53,35,35},{53,39,39},{53,50,50},{53,57,57},{53,66,66},{53,70,70},{53,74,74},
  {54,35,35},{54,39,39},{54,50,50},{54,57,57},{54,66,66},{54,70,70},{54,73,73},
  {55,35,35},{55,39,39},{55,50,50},{55,57,57},{55,66,66},{55,70,70},{55,72,72},
  {56,35,35},{56,39,39},{56,50,50},{56,57,57},{56,66,66},{56,70,70},{56,71,71},
  {57,36,36},{57,39,39},{57,50,50},{57,57,57},{57,66,66},{57,69,69},
  {58,37,39},{58,50,57},{58,66,68},
  {59,40,49},{59,58,65}
};

// ---------------- TIPOS ----------------
enum Tela { T_OVO, T_HOME, T_MENU, T_COMIDA, T_COMENDO, T_FESTA, T_PONG,
            T_BANHO, T_TV, T_JOGOS, T_FLAPPY, T_GENIUS, T_GALERIA,
            T_DORMIR, T_PEGA, T_PULA, T_COBRA };
enum App { APP_ESCOLHA, APP_PET, APP_OLHOS };
enum JogoEstado { J_PRONTO, J_JOGANDO, J_FIM };
enum GeniusEstado { G_INTRO, G_MOSTRA, G_JOGA, G_ACERTO, G_ERRO };
enum FlappyEstado { F_PRONTO, F_JOGANDO, F_MORREU };
enum Estado { ST_IDLE, ST_CARINHO, ST_SURPRESO, ST_BRINCAR, ST_COCEGAS, ST_DORMINDO, ST_ACORDANDO };
enum Expressao { EXP_NORMAL, EXP_PISCA, EXP_FELIZ, EXP_AMOR, EXP_SURPRESO, EXP_COCEGAS,
                 EXP_TRISTE, EXP_DORMINDO, EXP_SONOLENTO, EXP_FAME, EXP_MASTIGA, EXP_NAO,
                 EXP_CHEIO, EXP_TV };

struct Nota { uint16_t f; uint16_t d; };            // frequencia (Hz) e duracao (ms)
struct Botao {
  uint8_t pin; bool bruto; bool estavel; uint32_t mudou; uint32_t desde; bool longoDisparado;
  bool curto; bool longo; bool desceu;               // eventos validos so neste ciclo do loop
};
struct Coracao { float x, y, vy, dx, fase; uint8_t r; bool ativo; };
struct Particula { float x, y, vx, vy; uint8_t tipo; bool ativo; };
struct Balao { float x, y, vy; bool cheio; };
struct Bolha { int8_t x, y; uint8_t r; };            // bolhas de espuma no banho
struct Cano { float x; int gapY; bool pontuou; };    // flappy
struct Queda { float x, y; uint8_t tipo; bool ativo; };          // PEGA
struct Obst { float x; uint8_t w, h, tipo; };                    // PULA
// olhos de robo (usados em olhos.ino)
enum Emocao { EM_NEUTRO, EM_FELIZ, EM_TRISTE, EM_BRAVO, EM_AMOR, EM_SONO, EM_DESCONF, EM_SURPRESO, EM_TONTO, EM_DORME };
enum Boca   { BC_SORRISO, BC_SORRISAO, BC_TRISTE, BC_RETA, BC_O, BC_ONDA, BC_PEQUENA, BC_NENHUMA };
struct PerfilOlho { int8_t wl, hl, wr, hr, lid, baixo; uint8_t boca; };

// ---------------- VARIAVEIS GLOBAIS ----------------
Tela   tela   = T_OVO;
Estado estado = ST_IDLE;
float felicidade = 60.0f;            // 0..100
float saciedade  = 70.0f;            // 0..100 (100 = barriga cheia)

uint32_t ultimoTick = 0, ultimoFrame = 0;
float    dt = 0.0f;
uint32_t inicioEstado = 0, estadoAte = 0, ultimaInteracao = 0, brilhoAte = 0;
uint32_t proxPisca = 2000, piscaAte = 0;
uint32_t proxCoracaoCarinho = 0, proxCoracaoIdle = 5000, proxRoncoFome = 6000;
uint32_t inicioTela = 0;

// Touch
bool     toqueBruto = false, toqueEstavel = false;
uint32_t ultimaMudanca = 0, pressStart = 0, ultimoTapSolto = 0;
bool     tapElegivel = false;
uint8_t  tapCount = 0;

Botao btnA = { PIN_BTN_A };
Botao btnB = { PIN_BTN_B };

// Posicao de desenho do bichinho
int bx = POS_X, by = POS_Y;

// Audio
const Nota*    melAtual = nullptr;
uint8_t        melN = 0, melI = 0;
bool           melLoop = false, notaSilencio = false;
uint32_t       notaFim = 0, notaSilEm = 0;
Nota           sfxBuf[4];

// Menu / comida
uint8_t  menuSel = 0, comidaSel = 0;
uint32_t menuUltimaAcao = 0;
uint8_t  comidaTipo = 0, mordidas = 0;
bool     recusando = false;
#define N_MENU 7
const char* NOME_ITEM[N_MENU] = { "COMER", "BANHO", "TV", "JOGOS", "GALERIA", "DORMIR", "FESTA" };

// Festa
#define MAX_PART 28
#define N_BALOES 4
Particula parts[MAX_PART];
Balao     baloes[N_BALOES];
bool      invertido = false;
uint32_t  proxConfete = 0;

// Coracoes flutuantes
#define MAX_CORACOES 10
Coracao coracoes[MAX_CORACOES];

// Ovo
uint8_t ovoFase = 0;
bool    ovoSomFase[6];

// Pong
#define PONG_TOP 10
#define PONG_BOT 62
#define PAD_H    14
#define PAD_W    3
#define PAD_X_P  4
#define PAD_X_C  121
#define PONG_VENCE 5
const float PAD_VEL   = 75.0f;
const float CPU_VEL   = 58.0f;
const float VEL_INI   = 70.0f;
const float VEL_MAX   = 130.0f;
float   pY = 28, cY = 28, bolaX = 62, bolaY = 36, bolaVX = 0, bolaVY = 0, velBola = VEL_INI, cpuErro = 0;
int     placarP = 0, placarC = 0;
uint8_t pongFase = 0, pongFaseAntes = 1;   // 0 contagem, 1 jogando, 2 pausa, 3 fim
uint32_t contagemInicio = 0;
int8_t  ultimoBip = -1;
bool    pongVenceu = false;
int8_t  saqueDir = 1;

// Entradas extras
bool     toqueEvt = false;           // true so no ciclo em que o toque comecou
uint32_t ambosDesde = 0;             // A + B segurados (sair dos jogos)

// Banho
#define N_BOLHAS 26
Bolha    bolhas[N_BOLHAS];
float    espuma = 0;                 // 0..100
uint8_t  banhoFase = 0;              // 0 esfregando, 1 enxaguando
uint32_t banhoInicio = 0, proxBolha = 0;
bool     banhoAvisou = false, banhoPronto = false;
uint32_t banhoDicaAte = 0;

// TV
uint32_t tvInicio = 0, tvCanalDesde = 0;
uint8_t  tvCanal = 0;

// Galeria
uint8_t  galeriaIdx = 0;
bool     galeriaAuto = false;
uint32_t galeriaLegendaAte = 0, galeriaDicaAte = 0, galeriaProx = 0;

// Jogos
Preferences prefs;
uint8_t  jogoSel = 0;
uint16_t recFlappy = 0;
uint8_t  recGenius = 0;
uint16_t recPega = 0, recPula = 0, recCobra = 0;

// Qual programa esta rodando
App      app = APP_ESCOLHA;
bool     petIniciado = false;
bool     toqueSoltou = false;        // true so no ciclo em que o dedo saiu do sensor
uint32_t ambosGlobal = 0;            // A + B segurados (voltar a tela de escolha)

// Funcoes usadas antes de serem definidas
void abrirJogos(uint32_t now);
void iniciarFlappy(uint32_t now);
void iniciarGenius(uint32_t now);
void iniciarBanho(uint32_t now);
void iniciarTV(uint32_t now);
void iniciarGaleria(uint32_t now);
void iniciarDormir(uint32_t now);
void iniciarPega(uint32_t now);
void iniciarPula(uint32_t now);
void iniciarCobra(uint32_t now);
void petLoop(uint32_t now);
// (estas ficam nas outras abas: escolha.ino e olhos.ino)
void escolhaIniciar(uint32_t now);
void escolhaAtualizar(uint32_t now);
void escolhaDesenhar(uint32_t now);
void olhosIniciar(uint32_t now);
void olhosAtualizar(uint32_t now);
void olhosDesenhar(uint32_t now);

// ============================================================
//  AUDIO (buzzer passivo, sem travar o programa)
// ============================================================
#define N_P   0      // pausa
#define N_C4  262
#define N_E4  330
#define N_F4  349
#define N_G4  392
#define N_A4  440
#define N_B4  494
#define N_C5  523
#define N_D5  587
#define N_E5  659
#define N_F5  698
#define N_G5  784
#define N_A5  880
#define N_B5  988
#define N_C6  1047
#define N_E6  1319

const Nota MEL_NASCER[] PROGMEM = {
  {N_C5,120},{N_E5,120},{N_G5,120},{N_C6,260},{N_P,60},{N_G5,120},{N_C6,380},{N_P,100},
  {N_E5,110},{N_G5,110},{N_C6,110},{N_E6,260},{N_C6,130},{N_E6,600}
};
// "Parabens pra voce" (domínio publico)
const Nota MEL_FESTA[] PROGMEM = {
  {N_G4,210},{N_G4,70},{N_A4,280},{N_G4,280},{N_C5,280},{N_B4,560},{N_P,120},
  {N_G4,210},{N_G4,70},{N_A4,280},{N_G4,280},{N_D5,280},{N_C5,560},{N_P,120},
  {N_G4,210},{N_G4,70},{N_G5,280},{N_E5,280},{N_C5,280},{N_B4,280},{N_A4,280},{N_P,120},
  {N_F5,210},{N_F5,70},{N_E5,280},{N_C5,280},{N_D5,280},{N_C5,700},{N_P,500}
};
const Nota MEL_VITORIA[] PROGMEM = {
  {N_C5,100},{N_E5,100},{N_G5,100},{N_C6,300},{N_G5,100},{N_C6,500}
};
const Nota MEL_DERROTA[] PROGMEM = {
  {N_G4,220},{N_F4,220},{N_E4,220},{N_C4,600}
};
const Nota MEL_INICIO[]  PROGMEM = { {523,80},{659,80},{784,140} };
const Nota MEL_ERRO[]    PROGMEM = { {300,160},{220,160},{150,420} };
const Nota MEL_RECORDE[] PROGMEM = { {523,100},{659,100},{784,100},{1047,300} };
// chuveiro: "chiado" feito de tons rapidos
const Nota MEL_CHUVEIRO[] PROGMEM = {
  {2400,35},{1900,35},{2800,35},{2100,35},{2600,35},{1800,35},{3000,35},{2200,35}
};

void buzzerTom(uint16_t f) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
  ledcWriteTone(PIN_BUZZER, f);
#else
  ledcWriteTone(BZ_CANAL, f);
#endif
}

void buzzerInit() {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
  ledcAttach(PIN_BUZZER, 2000, 10);
#else
  ledcSetup(BZ_CANAL, 2000, 10);
  ledcAttachPin(PIN_BUZZER, BZ_CANAL);
#endif
  buzzerTom(0);
}

void pararSom() {
  melAtual = nullptr; notaSilencio = false;
  buzzerTom(0);
}

void iniciarNota(uint32_t now) {
  uint16_t f = pgm_read_word(&melAtual[melI].f);
  uint16_t d = pgm_read_word(&melAtual[melI].d);
  buzzerTom(f);
  notaFim = now + d;
  uint16_t gap = d / 4; if (gap > 20) gap = 20;
  notaSilencio = (f != 0);
  notaSilEm = notaFim - gap;
}

void tocar(const Nota* m, uint8_t n, bool repetir) {
  melAtual = m; melN = n; melI = 0; melLoop = repetir;
  iniciarNota(millis());
}
#define TOCAR(arr, rep) tocar((arr), sizeof(arr) / sizeof(Nota), (rep))

void sfx1(uint16_t f, uint16_t d) {
  sfxBuf[0].f = f; sfxBuf[0].d = d;
  tocar(sfxBuf, 1, false);
}
void sfx2(uint16_t f1, uint16_t d1, uint16_t f2, uint16_t d2) {
  sfxBuf[0].f = f1; sfxBuf[0].d = d1;
  sfxBuf[1].f = f2; sfxBuf[1].d = d2;
  tocar(sfxBuf, 2, false);
}
void sfx3(uint16_t f1, uint16_t d1, uint16_t f2, uint16_t d2, uint16_t f3, uint16_t d3) {
  sfxBuf[0].f = f1; sfxBuf[0].d = d1;
  sfxBuf[1].f = f2; sfxBuf[1].d = d2;
  sfxBuf[2].f = f3; sfxBuf[2].d = d3;
  tocar(sfxBuf, 3, false);
}

void atualizarSom(uint32_t now) {
  if (!melAtual) return;
  if (now >= notaFim) {
    melI++;
    if (melI >= melN) {
      if (melLoop) melI = 0; else { pararSom(); return; }
    }
    iniciarNota(now);
  } else if (notaSilencio && now >= notaSilEm) {
    buzzerTom(0); notaSilencio = false;
  }
}

// ============================================================
//  ENTRADAS
// ============================================================
void lerBotao(Botao &b, uint32_t now) {
  b.curto = b.longo = b.desceu = false;
  bool l = (digitalRead(b.pin) == LOW);
  if (l != b.bruto) { b.bruto = l; b.mudou = now; }
  if ((now - b.mudou) >= BTN_DEBOUNCE && b.estavel != b.bruto) {
    b.estavel = b.bruto;
    if (b.estavel) { b.desde = now; b.longoDisparado = false; b.desceu = true; }
    else if (!b.longoDisparado) b.curto = true;       // toque curto: detectado ao soltar
  }
  if (b.estavel && !b.longoDisparado && (now - b.desde) >= BTN_LONGO_MS) {
    b.longoDisparado = true; b.longo = true;
  }
}

// ============================================================
//  HELPERS DE DESENHO
// ============================================================
inline void P(int x, int y)                   { display.drawPixel(x + bx, y + by, SSD1306_WHITE); }
inline void H(int x0, int x1, int y)          { display.drawFastHLine(x0 + bx, y + by, x1 - x0 + 1, SSD1306_WHITE); }
inline void R(int x, int y, int w, int h)     { display.fillRect(x + bx, y + by, w, h, SSD1306_WHITE); }
inline void L(int x0, int y0, int x1, int y1) { display.drawLine(x0 + bx, y0 + by, x1 + bx, y1 + by, SSD1306_WHITE); }

void coracao(int cx, int cy, int r) {
  display.fillCircle(cx - r, cy, r, SSD1306_WHITE);
  display.fillCircle(cx + r, cy, r, SSD1306_WHITE);
  display.fillTriangle(cx - 2 * r, cy + 1, cx + 2 * r, cy + 1, cx, cy + 2 * r + 1, SSD1306_WHITE);
}

void textoCentro(const char* s, int y, uint8_t tam) {
  int w = (int)strlen(s) * 6 * tam;
  display.setTextSize(tam);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor((OLED_W - w) / 2, y);
  display.print(s);
}

void textoCentroX(const char* s, int cx, int y, uint8_t tam) {
  int w = (int)strlen(s) * 6 * tam;
  display.setTextSize(tam);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(cx - w / 2, y);
  display.print(s);
}

void passaro(int x, int y, bool asaCima) {       // 9 x 6 px
  display.fillRoundRect(x, y, 8, 6, 2, SSD1306_WHITE);
  display.drawPixel(x + 5, y + 1, SSD1306_BLACK);                     // olho
  display.drawPixel(x + 8, y + 3, SSD1306_WHITE);                     // bico
  display.drawPixel(x + 8, y + 2, SSD1306_WHITE);
  if (asaCima) display.drawLine(x + 1, y + 2, x + 3, y + 1, SSD1306_BLACK);
  else         display.drawLine(x + 1, y + 3, x + 3, y + 4, SSD1306_BLACK);
}

void desenharRuns(const uint8_t* t, uint16_t n, int dx, int dy) {
  for (uint16_t i = 0; i < n; i++) {
    uint8_t y  = pgm_read_byte(&t[i * 3]);
    uint8_t x0 = pgm_read_byte(&t[i * 3 + 1]);
    uint8_t x1 = pgm_read_byte(&t[i * 3 + 2]);
    display.drawFastHLine(x0 + dx, y + dy, x1 - x0 + 1, SSD1306_WHITE);
  }
}

// ---------------- CORACOES FLUTUANTES ----------------
void spawnCoracao() {
  for (auto &c : coracoes) {
    if (!c.ativo) {
      bool esq = random(2);
      c.x    = esq ? random(POS_X + 20, POS_X + 28) : random(POS_X + 80, POS_X + 88);
      c.dx   = esq ? -0.12f : 0.12f;
      c.y    = POS_Y + random(14, 42);
      c.vy   = random(50, 100) / 100.0f;
      c.fase = random(0, 628) / 100.0f;
      c.r    = random(2) ? 2 : 1;
      c.ativo = true;
      return;
    }
  }
}
void atualizarCoracoes() {
  for (auto &c : coracoes) {
    if (!c.ativo) continue;
    c.y -= c.vy; c.fase += 0.25f; c.x += c.dx + sinf(c.fase) * 0.5f;
    if (c.y < -6) c.ativo = false;
  }
}
void desenharCoracoes() {
  for (auto &c : coracoes) if (c.ativo) coracao((int)c.x, (int)c.y, c.r);
}

// ---------------- PARTICULAS (migalhas / confete) ----------------
void spawnPart(float x, float y, float vx, float vy, uint8_t tipo) {
  for (auto &p : parts) {
    if (!p.ativo) { p.x = x; p.y = y; p.vx = vx; p.vy = vy; p.tipo = tipo; p.ativo = true; return; }
  }
}
void atualizarParts(float gravidade) {
  for (auto &p : parts) {
    if (!p.ativo) continue;
    p.vy += gravidade * dt;
    p.x  += p.vx * dt;
    p.y  += p.vy * dt;
    if (p.y > OLED_H + 2 || p.y < -12 || p.x < -4 || p.x > OLED_W + 4) p.ativo = false;
  }
}
void desenharParts() {
  for (auto &p : parts) {
    if (!p.ativo) continue;
    int x = (int)p.x, y = (int)p.y;
    if (p.tipo == 0) display.drawPixel(x, y, SSD1306_WHITE);
    else if (p.tipo == 1) display.fillRect(x, y, 2, 2, SSD1306_WHITE);
    else if (p.tipo == 2) display.drawLine(x, y, x + 2, y + 1, SSD1306_WHITE);
    else if (p.tipo == 3) display.drawCircle(x, y, 2, SSD1306_WHITE);      // bolha
    else                  display.drawFastVLine(x, y, 3, SSD1306_WHITE);   // gota
  }
}
void limparParts() { for (auto &p : parts) p.ativo = false; }

// ---------------- COMIDAS ----------------
// 0 coxa | 1 pao | 2 cupcake | 3 hamburguer | 4 pizza | 5 sushi | 6 chocolate | 7 agua | 8 refri
#define N_COMIDAS 9
const char*   NOME_COMIDA[N_COMIDAS]  = { "COXA", "PAO", "CUPCAKE", "HAMBURGUER", "PIZZA", "SUSHI", "CHOCOLATE", "AGUA", "REFRI" };
const uint8_t GANHO_SACI[N_COMIDAS]   = {  35,     25,    20,        40,           35,      22,      15,          10,     18 };
const uint8_t GANHO_FELIZ[N_COMIDAS]  = {   4,      4,    14,         8,            8,       6,      16,           2,     12 };

// copo (tipo 7 = agua, tipo 8 = refrigerante). "mord" abaixa o nivel do liquido
void desenharCopo(int cx, int cy, uint8_t mord, bool refri) {
  int topo = cy - 10, nivel = cy - 6 + mord * 6;
  for (int y = topo; y <= cy + 11; y++) {
    int half = 8 - (((y - topo) * 2 + 10) / 21);
    display.drawPixel(cx - half, y, SSD1306_WHITE);
    display.drawPixel(cx + half, y, SSD1306_WHITE);
    if (y < nivel) continue;
    if (refri || y == nivel) {
      display.drawFastHLine(cx - half, y, 2 * half + 1, SSD1306_WHITE);
    } else {
      for (int x = cx - half + 1; x < cx + half; x++)
        if (((x + y) & 3) == 0) display.drawPixel(x, y, SSD1306_WHITE);   // agua "pontilhada"
    }
  }
  display.drawFastHLine(cx - 6, cy + 12, 13, SSD1306_WHITE);
  if (refri) {
    for (int y = nivel + 2; y < cy + 10; y += 4) {                         // bolhinhas
      display.drawPixel(cx - 3, y, SSD1306_BLACK);
      display.drawPixel(cx + 3, y + 2, SSD1306_BLACK);
    }
    display.drawLine(cx + 3, cy - 16, cx + 1, nivel, SSD1306_WHITE);      // canudo
    display.drawLine(cx + 4, cy - 16, cx + 2, nivel, SSD1306_WHITE);
    display.drawLine(cx + 1, nivel, cx - 1, cy + 6, SSD1306_BLACK);
    display.drawLine(cx + 2, nivel, cx, cy + 6, SSD1306_BLACK);
  } else {
    display.drawLine(cx - 2, cy - 7, cx - 2, cy - 4, SSD1306_WHITE);       // brilho do vidro (acima da agua)
  }
}

void desenharHamburguer(int cx, int cy) {
  int y0 = cy - 2;
  display.fillCircle(cx, y0, 9, SSD1306_WHITE);                            // pao de cima
  display.fillRect(cx - 10, y0 + 1, 21, 10, SSD1306_BLACK);
  display.drawPixel(cx - 4, y0 - 5, SSD1306_BLACK);                        // gergelim
  display.drawPixel(cx + 1, y0 - 6, SSD1306_BLACK);
  display.drawPixel(cx + 5, y0 - 3, SSD1306_BLACK);
  display.drawPixel(cx - 6, y0 - 2, SSD1306_BLACK);
  display.drawPixel(cx, y0 - 2, SSD1306_BLACK);
  for (int x = -10; x <= 10; x++) {                                        // alface ondulada
    int y = y0 + 2 + (((x + 20) / 2) & 1);
    display.drawPixel(cx + x, y, SSD1306_WHITE);
    display.drawPixel(cx + x, y + 1, SSD1306_WHITE);
  }
  display.fillRect(cx - 9, y0 + 6, 19, 3, SSD1306_WHITE);                  // carne
  display.fillRoundRect(cx - 9, y0 + 10, 19, 4, 2, SSD1306_WHITE);         // pao de baixo
}

void desenharPizza(int cx, int cy) {
  display.fillTriangle(cx - 10, cy - 5, cx + 10, cy - 5, cx, cy + 11, SSD1306_WHITE);
  display.fillRoundRect(cx - 11, cy - 10, 23, 4, 2, SSD1306_WHITE);        // borda
  display.fillCircle(cx - 4, cy - 1, 2, SSD1306_BLACK);                    // calabresa
  display.fillCircle(cx + 4, cy - 1, 2, SSD1306_BLACK);
  display.fillCircle(cx, cy + 5, 2, SSD1306_BLACK);
}

void desenharSushi(int cx, int cy) {
  display.drawRoundRect(cx - 9, cy - 1, 19, 11, 4, SSD1306_WHITE);         // arroz
  display.drawPixel(cx - 5, cy + 4, SSD1306_WHITE);
  display.drawPixel(cx - 1, cy + 7, SSD1306_WHITE);
  display.drawPixel(cx + 2, cy + 4, SSD1306_WHITE);
  display.drawPixel(cx + 6, cy + 7, SSD1306_WHITE);
  display.fillRoundRect(cx - 11, cy - 8, 23, 9, 4, SSD1306_WHITE);         // peixe
  display.drawLine(cx - 6, cy - 7, cx - 3, cy - 1, SSD1306_BLACK);
  display.drawLine(cx - 1, cy - 7, cx + 2, cy - 1, SSD1306_BLACK);
  display.drawLine(cx + 4, cy - 7, cx + 7, cy - 1, SSD1306_BLACK);
}

void desenharChocolate(int cx, int cy) {
  display.fillRoundRect(cx - 11, cy - 8, 23, 17, 2, SSD1306_WHITE);
  for (int i = -1; i <= 1; i++) display.drawFastVLine(cx + i * 6, cy - 8, 17, SSD1306_BLACK);
  display.drawFastHLine(cx - 11, cy - 3, 23, SSD1306_BLACK);
  display.drawFastHLine(cx - 11, cy + 3, 23, SSD1306_BLACK);
  display.drawPixel(cx - 9, cy - 6, SSD1306_BLACK);                        // brilho
  display.drawPixel(cx - 3, cy - 6, SSD1306_BLACK);
}

// (cx,cy) = centro (~22 px). "mord" 0..3 apaga pedacos (ou abaixa o liquido)
void desenharComida(uint8_t tipo, int cx, int cy, uint8_t mord) {
  if (mord >= 3) return;
  if (tipo >= 7) { desenharCopo(cx, cy, mord, tipo == 8); return; }
  if (tipo == 0) {                                   // COXA
    display.fillCircle(cx - 2, cy - 3, 7, SSD1306_WHITE);
    display.fillTriangle(cx + 1, cy - 8, cx + 6, cy + 1, cx - 2, cy + 4, SSD1306_WHITE);
    display.drawLine(cx + 1, cy + 1, cx + 8, cy + 8, SSD1306_WHITE);
    display.drawLine(cx + 2, cy + 1, cx + 9, cy + 8, SSD1306_WHITE);
    display.drawCircle(cx + 7, cy + 10, 2, SSD1306_WHITE);
    display.drawCircle(cx + 10, cy + 7, 2, SSD1306_WHITE);
    display.drawLine(cx - 6, cy - 5, cx - 4, cy - 7, SSD1306_BLACK);   // brilho
    display.drawPixel(cx - 7, cy - 3, SSD1306_BLACK);
  } else if (tipo == 1) {                            // PAO
    display.fillRoundRect(cx - 10, cy - 5, 21, 11, 4, SSD1306_WHITE);
    for (int o = -6; o <= 4; o += 5) {               // marcas diagonais
      display.drawLine(cx + o, cy + 4, cx + o + 3, cy - 3, SSD1306_BLACK);
    }
    display.drawFastHLine(cx - 8, cy - 5, 17, SSD1306_BLACK);
    display.drawPixel(cx - 10, cy - 5, SSD1306_BLACK);
    display.drawPixel(cx + 10, cy - 5, SSD1306_BLACK);
  } else if (tipo == 2) {                            // CUPCAKE
    display.fillTriangle(cx - 7, cy + 4, cx + 7, cy + 4, cx + 5, cy + 10, SSD1306_WHITE);
    display.fillTriangle(cx - 7, cy + 4, cx - 5, cy + 10, cx + 5, cy + 10, SSD1306_WHITE);
    display.drawLine(cx - 3, cy + 5, cx - 3, cy + 9, SSD1306_BLACK);
    display.drawLine(cx + 1, cy + 5, cx + 1, cy + 9, SSD1306_BLACK);
    display.drawLine(cx + 4, cy + 5, cx + 3, cy + 9, SSD1306_BLACK);
    display.fillCircle(cx, cy - 1, 5, SSD1306_WHITE);
    display.fillCircle(cx - 5, cy + 1, 3, SSD1306_WHITE);
    display.fillCircle(cx + 5, cy + 1, 3, SSD1306_WHITE);
    display.drawFastHLine(cx - 7, cy + 3, 15, SSD1306_BLACK);      // separa cobertura/forminha
    display.drawCircle(cx, cy - 8, 2, SSD1306_WHITE);              // cereja
    display.drawLine(cx + 1, cy - 10, cx + 3, cy - 12, SSD1306_WHITE);
    display.drawLine(cx - 2, cy - 2, cx + 1, cy - 4, SSD1306_BLACK);
  } else if (tipo == 3) desenharHamburguer(cx, cy);
  else if (tipo == 4)   desenharPizza(cx, cy);
  else if (tipo == 5)   desenharSushi(cx, cy);
  else                  desenharChocolate(cx, cy);
  if (mord == 1) display.fillCircle(cx - 9, cy - 1, 4, SSD1306_BLACK);
  if (mord == 2) { display.fillCircle(cx - 9, cy - 1, 5, SSD1306_BLACK); display.fillCircle(cx - 3, cy + 3, 6, SSD1306_BLACK); }
}

void miniCoxa(int cx, int cy) {
  display.fillCircle(cx - 1, cy - 1, 3, SSD1306_WHITE);
  display.drawLine(cx + 1, cy + 1, cx + 4, cy + 4, SSD1306_WHITE);
  display.drawPixel(cx + 5, cy + 3, SSD1306_WHITE);
  display.drawPixel(cx + 3, cy + 5, SSD1306_WHITE);
}

// ============================================================
//  BICHINHO (partes do rosto)
// ============================================================
void desenharCorpo() {
  for (size_t i = 0; i < sizeof(CORPO) / 3; i++) {
    uint8_t y  = pgm_read_byte(&CORPO[i][0]);
    uint8_t x0 = pgm_read_byte(&CORPO[i][1]);
    uint8_t x1 = pgm_read_byte(&CORPO[i][2]);
    H(x0, x1, y);
  }
  display.drawFastVLine(66 + bx, 0 + by, 7, SSD1306_WHITE);
  R(34, 3, 3, 4);
  R(69, 3, 3, 4);
  H(46, 48, 27); H(46, 47, 28);
  H(56, 58, 27); H(57, 58, 28);
}

void sobrancelhas(int y) { H(40, 42, y); H(62, 64, y); }

void olhoAberto(int x0) {
  H(x0 + 2, x0 + 5, 18); H(x0 + 1, x0 + 6, 19);
  R(x0, 20, 8, 5);
  H(x0 + 1, x0 + 6, 25); H(x0 + 2, x0 + 5, 26);
}
void olhoPisca(int x0) { R(x0, 22, 8, 2); }
void olhoFeliz(int x0) {
  L(x0, 24, x0 + 3, 20);     L(x0 + 4, 20, x0 + 7, 24);
  L(x0, 25, x0 + 3, 21);     L(x0 + 4, 21, x0 + 7, 25);
}
void olhoCoracao(int x0) { coracao(bx + x0 + 4, by + 21, 2); }
void olhoGrande(int x0) {
  olhoAberto(x0);
  H(x0 + 2, x0 + 5, 17); H(x0 + 2, x0 + 5, 27);
  display.fillRect(x0 + 3 + bx, 21 + by, 2, 3, SSD1306_BLACK);
}
void olhoCocegas(int x0, bool esq) {
  if (esq) {
    L(x0, 19, x0 + 6, 22); L(x0, 20, x0 + 6, 23);
    L(x0, 25, x0 + 6, 22); L(x0, 26, x0 + 6, 23);
  } else {
    L(x0 + 7, 19, x0 + 1, 22); L(x0 + 7, 20, x0 + 1, 23);
    L(x0 + 7, 25, x0 + 1, 22); L(x0 + 7, 26, x0 + 1, 23);
  }
}
void olhoMeio(int x0)  { R(x0, 22, 8, 3); H(x0 + 1, x0 + 6, 25); H(x0 + 2, x0 + 5, 26); }
void olhoDorme(int x0) { P(x0, 23); H(x0 + 1, x0 + 6, 24); P(x0 + 7, 23); }

// sorriso igual ao do quadro final da animacao do ovo
void bocaSorriso() { P(45, 31); P(46, 31); P(58, 31); P(59, 31); P(47, 32); P(57, 32); H(48, 56, 33); }
void bocaAberta()  { H(46, 58, 30); H(47, 57, 31); H(48, 56, 32); H(49, 55, 33); H(51, 53, 34); }
void bocaTriste()  { H(48, 56, 31); H(46, 47, 32); H(57, 58, 32); P(45, 33); P(59, 33); }
void bocaO()       { display.drawCircle(52 + bx, 32 + by, 3, SSD1306_WHITE); }
void bocaDorme()   { H(49, 55, 32); }

// barriga: cresce quando a saciedade passa de 100 (comeu demais)
void desenharBarriga() {
  float k = (saciedade - 100.0f) / 50.0f;
  if (k < 0) k = 0;
  if (k > 1) k = 1;
  int rx = 18 + (int)(k * 10.0f), ry = 7 + (int)(k * 5.0f);
  int cx = 52 + bx, cy = 47 + by;
  display.fillRect(26 + bx, 44 + by, 56, 16, SSD1306_BLACK);   // apaga pernas e rabinho para redesenhar redondo
  display.fillRect(72 + bx, 40 + by, 10, 4, SSD1306_BLACK);    // ponta do rabinho
  int w[26];
  for (int i = 0; i <= 2 * ry; i++) {                // apaga o miolo
    int dy = i - ry;
    float f = 1.0f - (float)(dy * dy) / (float)(ry * ry);
    w[i] = (int)(rx * sqrtf(f < 0 ? 0 : f) + 0.5f);
    display.drawFastHLine(cx - w[i], cy + dy, 2 * w[i] + 1, SSD1306_BLACK);
  }
  for (int i = 0; i <= 2 * ry; i++) {                // contorno
    int prev = (i == 0) ? 0 : w[i - 1];
    int a = min(w[i], prev), b = max(w[i], prev);
    display.drawFastHLine(cx - b, cy + i - ry, b - a + 1, SSD1306_WHITE);
    display.drawFastHLine(cx + a, cy + i - ry, b - a + 1, SSD1306_WHITE);
  }
  int yf = min(59, cy - by + ry + 1) + by;           // pezinhos
  display.drawFastHLine(cx - 13, yf, 7, SSD1306_WHITE);
  display.drawFastHLine(cx + 7, yf, 7, SSD1306_WHITE);
  display.drawPixel(cx, cy + 1, SSD1306_WHITE);      // umbigo
  display.drawPixel(cx - rx / 2, cy - ry / 2, SSD1306_WHITE);   // brilho
  display.drawPixel(cx - rx / 2 + 1, cy - ry / 2 - 1, SSD1306_WHITE);
}

void desenharBicho(Expressao e, uint32_t now) {
  desenharCorpo();
  if (saciedade > 100.0f) desenharBarriga();
  switch (e) {
    case EXP_NORMAL:    sobrancelhas(15); olhoAberto(OLHO_E); olhoAberto(OLHO_D); bocaSorriso(); break;
    case EXP_PISCA:     sobrancelhas(15); olhoPisca(OLHO_E); olhoPisca(OLHO_D); bocaSorriso(); break;
    case EXP_FELIZ:     sobrancelhas(15); olhoFeliz(OLHO_E); olhoFeliz(OLHO_D); bocaAberta(); break;
    case EXP_AMOR:      sobrancelhas(15); olhoCoracao(OLHO_E); olhoCoracao(OLHO_D); bocaAberta(); break;
    case EXP_SURPRESO:  sobrancelhas(12); olhoGrande(OLHO_E); olhoGrande(OLHO_D); bocaO(); break;
    case EXP_COCEGAS:   olhoCocegas(OLHO_E, true); olhoCocegas(OLHO_D, false); bocaAberta(); break;
    case EXP_TRISTE:
      olhoMeio(OLHO_E); olhoMeio(OLHO_D);
      L(37, 17, 44, 13); L(60, 13, 67, 17);
      bocaTriste();
      R(OLHO_E + 2, 27 + (int)((now / 110) % 12), 2, 2);
      break;
    case EXP_DORMINDO:  olhoDorme(OLHO_E); olhoDorme(OLHO_D); bocaDorme(); break;
    case EXP_SONOLENTO:
      olhoMeio(OLHO_E); olhoMeio(OLHO_D);
      H(OLHO_E - 1, OLHO_E + 8, 20); H(OLHO_D - 1, OLHO_D + 8, 20);
      bocaDorme(); break;
    case EXP_FAME:      // olhos grandes, sobrancelhas tristes, boquinha "o"
      olhoAberto(OLHO_E); olhoAberto(OLHO_D);
      L(37, 16, 44, 13); L(60, 13, 67, 16);
      bocaO(); break;
    case EXP_MASTIGA:
      olhoFeliz(OLHO_E); olhoFeliz(OLHO_D);
      if ((now / 130) % 2) bocaSorriso(); else bocaDorme();
      break;
    case EXP_NAO:
      olhoMeio(OLHO_E); olhoMeio(OLHO_D);
      L(37, 17, 44, 13); L(60, 13, 67, 17);
      bocaTriste(); break;
    case EXP_CHEIO:     // barrigao: olhos sonolentos e sorriso satisfeito
      olhoMeio(OLHO_E); olhoMeio(OLHO_D);
      H(OLHO_E - 1, OLHO_E + 8, 20); H(OLHO_D - 1, OLHO_D + 8, 20);
      bocaSorriso(); break;
    case EXP_TV:        // olhando para a direita (onde fica a TV)
      sobrancelhas(15); olhoAberto(OLHO_E); olhoAberto(OLHO_D);
      display.fillRect(bx + OLHO_E + 4, by + 21, 3, 4, SSD1306_BLACK);
      display.fillRect(bx + OLHO_D + 4, by + 21, 3, 4, SSD1306_BLACK);
      bocaSorriso(); break;
  }
}

void desenharZzz(uint32_t now) {
  display.setTextColor(SSD1306_WHITE);
  for (int i = 0; i < 3; i++) {
    float t = fmodf(now / 1000.0f + i * 0.8f, 2.4f);
    display.setTextSize(t > 1.2f ? 2 : 1);
    display.setCursor(POS_X + 82 + (int)(t * 6), 38 - (int)(t * 14));
    display.print('z');
  }
}

void desenharBarras(uint32_t now) {
  // felicidade (esquerda)
  coracao(5, 4, 1);
  display.drawRect(1, 12, 9, 50, SSD1306_WHITE);
  int h = (int)(felicidade / 100.0f * 46.0f);
  if (h > 0) display.fillRect(3, 60 - h, 5, h, SSD1306_WHITE);
  // fome (direita)
  bool pisca = (saciedade < LIMITE_FOME) && ((now / 400) % 2);
  if (!pisca) miniCoxa(121, 4);
  display.drawRect(118, 12, 9, 50, SSD1306_WHITE);
  h = (int)(min(saciedade, 100.0f) / 100.0f * 46.0f);
  if (h > 0) display.fillRect(120, 60 - h, 5, h, SSD1306_WHITE);
}

// ============================================================
//  TRANSICOES ENTRE TELAS
// ============================================================
void voltarHome(uint32_t now) {
  tela = T_HOME; estado = ST_IDLE; inicioTela = now;
  tapCount = 0; tapElegivel = false; ultimaInteracao = now;
  if (toqueEstavel) pressStart = now;
  if (invertido) { display.invertDisplay(false); invertido = false; }
  limparParts();
}
void abrirMenuEm(uint32_t now, uint8_t sel) {
  tela = T_MENU; menuSel = sel; menuUltimaAcao = now; inicioTela = now;
  sfx1(1400, 25);
}
void abrirMenu(uint32_t now) { abrirMenuEm(now, 0); }
void abrirJogos(uint32_t now) {
  tela = T_JOGOS; menuUltimaAcao = now; inicioTela = now;
  limparParts();
  if (invertido) { display.invertDisplay(false); invertido = false; }
  sfx1(1400, 25);
}
void abrirComida(uint32_t now) {
  tela = T_COMIDA; comidaSel = 0; menuUltimaAcao = now; inicioTela = now;
  sfx1(1400, 25);
}
void iniciarComer(uint32_t now, bool recusa) {
  tela = T_COMENDO; comidaTipo = comidaSel; mordidas = 0; recusando = recusa; inicioTela = now;
  limparParts();
  if (recusa) sfx2(300, 120, 200, 260);
}
void iniciarFesta(uint32_t now) {
  tela = T_FESTA; inicioTela = now; proxConfete = now; limparParts();
  const float xs[N_BALOES] = { 8, 24, 104, 120 };
  for (int i = 0; i < N_BALOES; i++) {
    baloes[i].x = xs[i]; baloes[i].y = 70 + random(0, 40);
    baloes[i].vy = random(14, 27); baloes[i].cheio = (i % 2 == 0);
  }
  TOCAR(MEL_FESTA, true);
}
void iniciarOvo(uint32_t now) {
  tela = T_OVO; inicioTela = now; ovoFase = 0;
}

// ============================================================
//  PONG - logica
// ============================================================
void pongSacar(uint32_t now, int8_t dir) {
  saqueDir = dir; bolaX = 62; bolaY = 36; bolaVX = 0; bolaVY = 0; velBola = VEL_INI;
  pongFase = 0; contagemInicio = now; ultimoBip = -1; cpuErro = 0;
}
void iniciarPong(uint32_t now) {
  tela = T_PONG; inicioTela = now;
  placarP = placarC = 0; pY = cY = 28; pongVenceu = false;
  pongSacar(now, 1);
}
void pongRebater(int8_t dir, float topoPaleta) {
  float off = ((bolaY + 1.5f) - (topoPaleta + PAD_H / 2.0f)) / (PAD_H / 2.0f);
  if (off > 1) off = 1; if (off < -1) off = -1;
  velBola = min(velBola * 1.06f, VEL_MAX);
  float ang = off * 0.96f;                      // ~55 graus no maximo
  bolaVX = dir * velBola * cosf(ang);
  bolaVY = velBola * sinf(ang);
  sfx1(880, 35);
}
void pongPonto(uint32_t now, bool doJogador) {
  if (doJogador) placarP++; else placarC++;
  if (placarP >= PONG_VENCE || placarC >= PONG_VENCE) {
    pongFase = 3; pongVenceu = (placarP >= PONG_VENCE);
    if (pongVenceu) { felicidade = min(100.0f, felicidade + 10.0f); TOCAR(MEL_VITORIA, false); }
    else            { felicidade = min(100.0f, felicidade + 3.0f);  TOCAR(MEL_DERROTA, false); }
    return;
  }
  if (doJogador) sfx2(660, 80, 988, 140); else sfx2(330, 110, 220, 200);
  pongSacar(now, doJogador ? 1 : -1);          // saca para quem tomou o ponto
}
void pongAlternarPausa(uint32_t now) {
  if (pongFase == 3) return;
  if (pongFase == 2) {
    if (pongFaseAntes == 0) { pongFase = 0; contagemInicio = now; ultimoBip = -1; }
    else pongFase = pongFaseAntes;
    sfx1(700, 40);
  } else {
    pongFaseAntes = pongFase; pongFase = 2; sfx1(500, 40);
  }
}
void atualizarPong(uint32_t now) {
  // fim de jogo / pausa tratam os botoes de forma diferente
  if (pongFase == 3) {
    if (btnB.curto) { iniciarPong(now); return; }
    if (btnA.curto || btnA.longo) { pararSom(); abrirJogos(now); return; }
    return;
  }
  if (pongFase == 2) {
    if (btnB.curto) { pararSom(); abrirJogos(now); }
    return;
  }

  // paleta do jogador
  if (btnA.estavel) pY -= PAD_VEL * dt;
  if (btnB.estavel) pY += PAD_VEL * dt;
  if (pY < PONG_TOP) pY = PONG_TOP;
  if (pY > PONG_BOT - PAD_H) pY = PONG_BOT - PAD_H;

  // paleta do computador
  float alvo = (PONG_TOP + PONG_BOT - PAD_H) / 2.0f;
  if (pongFase == 1 && bolaVX > 0) alvo = bolaY + 1.5f + cpuErro - PAD_H / 2.0f;
  float d = alvo - cY;
  float passo = CPU_VEL * dt;
  if (d > 2) cY += min(passo, d); else if (d < -2) cY -= min(passo, -d);
  if (cY < PONG_TOP) cY = PONG_TOP;
  if (cY > PONG_BOT - PAD_H) cY = PONG_BOT - PAD_H;

  if (pongFase == 0) {                          // contagem 3-2-1
    int n = (now - contagemInicio) / 500;
    if (n != ultimoBip && n < 3) { ultimoBip = n; sfx1(700, 80); }
    if (n >= 3) {
      float ang = random(-25, 26) * PI / 180.0f;
      bolaVX = saqueDir * velBola * cosf(ang);
      bolaVY = velBola * sinf(ang);
      pongFase = 1; sfx1(1100, 160);
    }
    return;
  }

  // bola
  bolaX += bolaVX * dt;
  bolaY += bolaVY * dt;
  if (bolaY < PONG_TOP)      { bolaY = PONG_TOP;      bolaVY = -bolaVY; sfx1(440, 25); }
  if (bolaY > PONG_BOT - 3)  { bolaY = PONG_BOT - 3;  bolaVY = -bolaVY; sfx1(440, 25); }

  if (bolaVX < 0 && bolaX <= PAD_X_P + PAD_W && bolaX + 3 >= PAD_X_P &&
      bolaY + 3 >= pY && bolaY <= pY + PAD_H) {
    bolaX = PAD_X_P + PAD_W;
    pongRebater(1, pY);
  } else if (bolaVX > 0 && bolaX + 3 >= PAD_X_C && bolaX <= PAD_X_C + PAD_W &&
             bolaY + 3 >= cY && bolaY <= cY + PAD_H) {
    bolaX = PAD_X_C - 3;
    pongRebater(-1, cY);
    cpuErro = random(-6, 7);
  }

  if (bolaX < -4)             pongPonto(now, false);
  else if (bolaX > OLED_W + 1) pongPonto(now, true);
}

void desenharPong(uint32_t now) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(2, 1);   display.print("VOCE "); display.print(placarP);
  display.setCursor(92, 1);  display.print(placarC); display.print(" CPU");
  display.drawFastHLine(0, 9, OLED_W, SSD1306_WHITE);
  display.drawFastHLine(0, 63, OLED_W, SSD1306_WHITE);
  for (int y = 12; y < 62; y += 5) display.drawFastVLine(63, y, 2, SSD1306_WHITE);
  display.fillRect(PAD_X_P, (int)pY, PAD_W, PAD_H, SSD1306_WHITE);
  display.fillRect(PAD_X_C, (int)cY, PAD_W, PAD_H, SSD1306_WHITE);

  if (pongFase == 0) {
    int n = (now - contagemInicio) / 500;
    char s[2] = { (char)('3' - (n > 2 ? 2 : n)), 0 };
    textoCentro(s, 24, 2);
  } else {
    display.fillRect((int)bolaX, (int)bolaY, 3, 3, SSD1306_WHITE);
  }

  if (pongFase == 2) {
    display.fillRect(14, 18, 100, 30, SSD1306_BLACK);
    display.drawRect(14, 18, 100, 30, SSD1306_WHITE);
    textoCentro("PAUSA", 22, 1);
    textoCentro("toque = volta", 32, 1);
    textoCentro("B = sair", 40, 1);
  } else if (pongFase == 3) {
    display.fillRect(10, 16, 108, 34, SSD1306_BLACK);
    display.drawRect(10, 16, 108, 34, SSD1306_WHITE);
    textoCentro(pongVenceu ? "VOCE VENCEU!" : "CPU VENCEU", 21, 1);
    textoCentro("B = de novo", 32, 1);
    textoCentro("A = sair", 40, 1);
  }
  display.display();
}

// ============================================================
//  OVO (animacao de nascimento)
// ============================================================
void atualizarDesenharOvo(uint32_t now) {
  uint32_t t = now - inicioTela;

  uint8_t fase = (t < 500) ? 0 : (t < 2400) ? 1 : (t < 3800) ? 2 : (t < 5100) ? 3 : (t < 6500) ? 4 : 5;
  if (fase != ovoFase) {
    ovoFase = fase;
    if (fase == 2) sfx2(260, 60, 180, 90);
    if (fase == 3) sfx3(300, 50, 200, 60, 150, 100);
    if (fase == 4) sfx3(330, 60, 220, 70, 130, 140);
    if (fase == 5) { TOCAR(MEL_NASCER, false); for (int i = 0; i < 4; i++) spawnCoracao(); }
  }
  // tic-tac do ovo balancando
  static uint32_t proxTic = 0;
  if (fase == 1 && t > 1000 && now >= proxTic) { sfx1(320, 25); proxTic = now + 450; }

  display.clearDisplay();
  int sx = 0;
  if (fase == 1 && t > 1200)  sx = ((t / 110) % 2) ? 1 : -1;
  if (fase == 2)              sx = ((t / 100) % 2) ? 1 : -1;
  if (fase == 3)              sx = ((t / 80)  % 2) ? 2 : -2;
  if (fase == 4)              sx = ((t / 120) % 2) ? 1 : -1;

  if      (fase == 1) desenharRuns(&EGG_F1[0][0], EGG_F1_N, sx, 0);
  else if (fase == 2) desenharRuns(&EGG_F2[0][0], EGG_F2_N, sx, 0);
  else if (fase == 3) desenharRuns(&EGG_F3[0][0], EGG_F3_N, sx, 0);
  else if (fase == 4) desenharRuns(&EGG_F4[0][0], EGG_F4_N, sx, 0);
  else if (fase == 5) {
    uint32_t t2 = t - 6500;
    if (t2 < 700) { bx = 0; by = 0; }
    else if (t2 < 1500) {
      float k = (t2 - 700) / 800.0f;
      bx = (int)(POS_X * k); by = (int)(POS_Y * k);
    } else { bx = POS_X; by = POS_Y; }
    if (t2 > 1500) {
      static uint32_t proxCor = 0;
      if (now >= proxCor) { spawnCoracao(); proxCor = now + 350; }
    }
    atualizarCoracoes();
    desenharBicho(t2 > 1500 ? EXP_FELIZ : EXP_NORMAL, now);
    desenharCoracoes();
    if (t2 > 3600) voltarHome(now);
  }
  display.display();
}

// ============================================================
//  MENU / COMIDA
// ============================================================
void desenharIconeFesta(int cx, int cy) {
  display.fillTriangle(cx - 8, cy + 9, cx + 8, cy + 9, cx, cy - 10, SSD1306_WHITE);
  display.drawLine(cx - 5, cy + 2, cx + 5, cy + 2, SSD1306_BLACK);
  display.drawLine(cx - 3, cy - 3, cx + 3, cy - 3, SSD1306_BLACK);
  display.fillCircle(cx, cy - 11, 2, SSD1306_WHITE);
  display.drawPixel(cx - 12, cy - 4, SSD1306_WHITE);
  display.drawPixel(cx + 12, cy - 6, SSD1306_WHITE);
  display.drawPixel(cx + 11, cy + 4, SSD1306_WHITE);
}
void desenharIconePong(int cx, int cy) {
  display.fillRect(cx - 12, cy - 8, 3, 12, SSD1306_WHITE);
  display.fillRect(cx + 9, cy - 3, 3, 12, SSD1306_WHITE);
  display.fillRect(cx - 2, cy - 1, 3, 3, SSD1306_WHITE);
}
void desenharIconeBanho(int cx, int cy) {
  display.fillRect(cx - 13, cy + 1, 27, 3, SSD1306_WHITE);                 // borda da banheira
  display.fillRoundRect(cx - 11, cy + 3, 23, 9, 4, SSD1306_WHITE);
  display.fillRect(cx - 9, cy + 12, 3, 2, SSD1306_WHITE);                  // pes
  display.fillRect(cx + 7, cy + 12, 3, 2, SSD1306_WHITE);
  display.drawCircle(cx - 6, cy - 3, 3, SSD1306_WHITE);                    // bolhas
  display.drawCircle(cx + 2, cy - 7, 4, SSD1306_WHITE);
  display.drawCircle(cx + 9, cy - 2, 2, SSD1306_WHITE);
}
void desenharIconeTV(int cx, int cy) {
  display.drawRoundRect(cx - 12, cy - 7, 25, 19, 3, SSD1306_WHITE);
  display.drawLine(cx - 3, cy - 7, cx - 8, cy - 12, SSD1306_WHITE);        // antenas
  display.drawLine(cx + 3, cy - 7, cx + 8, cy - 12, SSD1306_WHITE);
  for (int y = cy - 4; y < cy + 9; y++)                                    // tela "chuvisco"
    for (int x = cx - 9; x < cx + 7; x++)
      if (((x + y) & 1) == 0 && ((x * 3 + y) % 5) != 0) display.drawPixel(x, y, SSD1306_WHITE);
  display.drawPixel(cx + 10, cy - 3, SSD1306_WHITE);
  display.drawPixel(cx + 10, cy + 1, SSD1306_WHITE);
}
void desenharIconeJogos(int cx, int cy) {
  display.fillRoundRect(cx - 13, cy - 5, 27, 14, 6, SSD1306_WHITE);        // controle de video game
  display.drawFastHLine(cx - 10, cy + 2, 7, SSD1306_BLACK);
  display.drawFastVLine(cx - 7, cy - 1, 7, SSD1306_BLACK);
  display.fillCircle(cx + 6, cy, 1, SSD1306_BLACK);
  display.fillCircle(cx + 10, cy + 3, 1, SSD1306_BLACK);
}
void desenharIconeGaleria(int cx, int cy) {
  display.drawRect(cx - 12, cy - 9, 25, 19, SSD1306_WHITE);                // quadro com paisagem
  display.drawRect(cx - 10, cy - 7, 21, 15, SSD1306_WHITE);
  display.fillTriangle(cx - 9, cy + 7, cx - 3, cy - 2, cx + 3, cy + 7, SSD1306_WHITE);
  display.fillTriangle(cx - 1, cy + 7, cx + 4, cy + 1, cx + 9, cy + 7, SSD1306_WHITE);
  display.fillCircle(cx + 6, cy - 3, 2, SSD1306_WHITE);
}
void desenharIconeDormir(int cx, int cy) {
  display.fillCircle(cx - 3, cy + 1, 9, SSD1306_WHITE);                    // lua
  display.fillCircle(cx + 2, cy - 3, 8, SSD1306_BLACK);
  display.drawFastHLine(cx + 5, cy - 9, 4, SSD1306_WHITE);                 // "z"
  display.drawLine(cx + 8, cy - 9, cx + 5, cy - 6, SSD1306_WHITE);
  display.drawFastHLine(cx + 5, cy - 6, 4, SSD1306_WHITE);
  display.drawPixel(cx + 9, cy + 5, SSD1306_WHITE);                        // estrelinhas
  display.drawFastHLine(cx + 6, cy + 9, 3, SSD1306_WHITE);
  display.drawFastVLine(cx + 7, cy + 8, 3, SSD1306_WHITE);
}
void desenharIconeMenu(uint8_t i, int cx, int cy) {
  switch (i) {
    case 0:  desenharComida(0, cx - 1, cy - 2, 0); break;
    case 1:  desenharIconeBanho(cx, cy);   break;
    case 2:  desenharIconeTV(cx, cy);      break;
    case 3:  desenharIconeJogos(cx, cy);   break;
    case 4:  desenharIconeGaleria(cx, cy); break;
    case 5:  desenharIconeDormir(cx, cy);  break;
    default: desenharIconeFesta(cx, cy);   break;
  }
}

// primeiro item visivel numa lista de 3 janelas que acompanha a selecao
uint8_t topoJanela(uint8_t sel, uint8_t total) {
  int t = (int)sel - 1;
  if (t > (int)total - 3) t = (int)total - 3;
  if (t < 0) t = 0;
  return (uint8_t)t;
}

void atualizarMenu(uint32_t now) {
  if (btnA.curto) { menuSel = (menuSel + 1) % N_MENU; menuUltimaAcao = now; sfx1(1200, 20); }
  if (btnA.longo) { voltarHome(now); return; }
  if (btnB.curto) {
    menuUltimaAcao = now;
    switch (menuSel) {
      case 0: abrirComida(now);    break;
      case 1: iniciarBanho(now);   break;
      case 2: iniciarTV(now);      break;
      case 3: abrirJogos(now);     break;
      case 4: iniciarGaleria(now); break;
      case 5: iniciarDormir(now);  break;
      default: iniciarFesta(now);  break;
    }
    return;
  }
  if (now - menuUltimaAcao > MENU_TIMEOUT) voltarHome(now);
}

void desenharMenu(uint32_t now) {
  display.clearDisplay();
  const int cxs[3] = { 22, 64, 106 };
  uint8_t topo = topoJanela(menuSel, N_MENU);
  for (int i = 0; i < 3; i++) desenharIconeMenu(topo + i, cxs[i], 24);
  display.drawRoundRect(cxs[menuSel - topo] - 15, 3, 30, 40, 4, SSD1306_WHITE);
  if (topo > 0)            display.fillTriangle(1, 24, 5, 20, 5, 28, SSD1306_WHITE);
  if (topo + 3 < N_MENU)   display.fillTriangle(126, 24, 122, 20, 122, 28, SSD1306_WHITE);
  textoCentro(NOME_ITEM[menuSel], 47, 2);
  char c[8]; snprintf(c, sizeof(c), "%d/%d", menuSel + 1, N_MENU);
  display.setTextSize(1); display.setCursor(0, 57); display.print(c);
  display.display();
}

// ----- menu de jogos -----
#define N_JOGOS 6
const char* NOME_JOGO[N_JOGOS] = { "PONG", "FLAPPY", "GENIUS", "PEGA", "PULA", "COBRA" };

void desenharIconeFlappy(int cx, int cy, uint32_t now) {
  display.fillRect(cx + 5, cy - 12, 8, 10, SSD1306_WHITE);
  display.fillRect(cx + 4, cy - 5, 10, 3, SSD1306_WHITE);
  display.fillRect(cx + 4, cy + 6, 10, 3, SSD1306_WHITE);
  display.fillRect(cx + 5, cy + 9, 8, 5, SSD1306_WHITE);
  passaro(cx - 12, cy - 2 + (int)(2.0f * sinf(now / 220.0f)), (now / 250) % 2);
}
void desenharIconeGenius(int cx, int cy, uint32_t now) {
  int aceso = (now / 400) % 3;
  for (int i = 0; i < 3; i++) {
    int x = cx - 13 + i * 9;
    if (i == aceso) display.fillRect(x, cy - 9, 8, 18, SSD1306_WHITE);
    else            display.drawRect(x, cy - 9, 8, 18, SSD1306_WHITE);
  }
}

// mini tamarino (14 x 13 px) usado nos jogos novos
void miniPet(int x, int y, bool boca, int perna) {
  display.drawRoundRect(x, y + 2, 14, 9, 3, SSD1306_WHITE);
  display.fillRect(x + 1, y, 3, 3, SSD1306_WHITE);                         // orelhas
  display.fillRect(x + 10, y, 3, 3, SSD1306_WHITE);
  display.fillRect(x + 3, y + 5, 2, 2, SSD1306_WHITE);                     // olhos
  display.fillRect(x + 9, y + 5, 2, 2, SSD1306_WHITE);
  if (boca) display.fillRect(x + 5, y + 8, 4, 2, SSD1306_WHITE);
  else      display.drawFastHLine(x + 5, y + 8, 4, SSD1306_WHITE);
  if (perna == 0) { display.fillRect(x + 3, y + 11, 2, 2, SSD1306_WHITE);  display.fillRect(x + 9, y + 11, 2, 2, SSD1306_WHITE); }
  else            { display.fillRect(x + 2, y + 11, 2, 2, SSD1306_WHITE);  display.fillRect(x + 10, y + 11, 2, 2, SSD1306_WHITE); }
}
void desenharIconePega(int cx, int cy) {
  display.fillCircle(cx - 7, cy - 6, 3, SSD1306_WHITE);
  display.fillTriangle(cx + 3, cy - 10, cx + 9, cy - 10, cx + 6, cy - 3, SSD1306_WHITE);
  display.fillRect(cx - 2, cy - 1, 4, 4, SSD1306_WHITE);
  miniPet(cx - 7, cy + 5, true, 0);
}
void desenharIconePula(int cx, int cy, uint32_t now) {
  int sobe = ((now / 500) % 2) ? 6 : 0;
  miniPet(cx - 12, cy + 1 - sobe, false, 0);
  display.drawFastHLine(cx - 13, cy + 15, 27, SSD1306_WHITE);
  display.fillRect(cx + 6, cy + 5, 3, 10, SSD1306_WHITE);
  display.fillRect(cx + 4, cy + 8, 2, 3, SSD1306_WHITE);
  display.fillRect(cx + 9, cy + 7, 2, 3, SSD1306_WHITE);
}
void desenharIconeCobra(int cx, int cy) {
  const int8_t p[7][2] = { {-10, 5}, {-6, 5}, {-2, 5}, {-2, 1}, {2, 1}, {6, 1}, {6, -3} };
  for (int i = 0; i < 7; i++) display.fillRect(cx + p[i][0], cy + p[i][1], 3, 3, SSD1306_WHITE);
  display.fillRect(cx + 5, cy - 8, 5, 5, SSD1306_WHITE);                  // cabeca
  display.drawPixel(cx + 7, cy - 7, SSD1306_BLACK);
  display.drawFastHLine(cx - 9, cy - 5, 3, SSD1306_WHITE);                 // comidinha
  display.drawFastVLine(cx - 8, cy - 6, 3, SSD1306_WHITE);
}

void atualizarJogos(uint32_t now) {
  if (btnA.curto) { jogoSel = (jogoSel + 1) % N_JOGOS; menuUltimaAcao = now; sfx1(1200, 20); }
  if (btnA.longo) { abrirMenuEm(now, 3); return; }
  if (btnB.curto) {
    switch (jogoSel) {
      case 0: iniciarPong(now);   break;
      case 1: iniciarFlappy(now); break;
      case 2: iniciarGenius(now); break;
      case 3: iniciarPega(now);   break;
      case 4: iniciarPula(now);   break;
      default: iniciarCobra(now); break;
    }
    return;
  }
  if (now - menuUltimaAcao > MENU_TIMEOUT) voltarHome(now);
}

void desenharJogos(uint32_t now) {
  display.clearDisplay();
  const int cxs[3] = { 22, 64, 106 };
  uint8_t topo = topoJanela(jogoSel, N_JOGOS);
  for (int i = 0; i < 3; i++) {
    switch (topo + i) {
      case 0: desenharIconePong(cxs[i], 24);        break;
      case 1: desenharIconeFlappy(cxs[i], 24, now); break;
      case 2: desenharIconeGenius(cxs[i], 24, now); break;
      case 3: desenharIconePega(cxs[i], 24);        break;
      case 4: desenharIconePula(cxs[i], 24, now);   break;
      default: desenharIconeCobra(cxs[i], 24);      break;
    }
  }
  display.drawRoundRect(cxs[jogoSel - topo] - 15, 3, 30, 40, 4, SSD1306_WHITE);
  if (topo > 0)            display.fillTriangle(1, 24, 5, 20, 5, 28, SSD1306_WHITE);
  if (topo + 3 < N_JOGOS)  display.fillTriangle(126, 24, 122, 20, 122, 28, SSD1306_WHITE);
  textoCentro(NOME_JOGO[jogoSel], 47, 2);
  char c[8]; snprintf(c, sizeof(c), "%d/%d", jogoSel + 1, N_JOGOS);
  display.setTextSize(1); display.setCursor(0, 57); display.print(c);
  display.display();
}

// ----- escolher o que comer -----
void atualizarComida(uint32_t now) {
  if (btnA.curto) { comidaSel = (comidaSel + 1) % N_COMIDAS; menuUltimaAcao = now; sfx1(1200, 20); }
  if (btnA.longo) { voltarHome(now); return; }
  if (btnB.curto) { iniciarComer(now, saciedade >= LIMITE_CHEIO); return; }
  if (now - menuUltimaAcao > MENU_TIMEOUT) voltarHome(now);
}

void desenharComidaTela(uint32_t now) {
  display.clearDisplay();
  const int cxs[3] = { 22, 64, 106 };
  uint8_t topo = topoJanela(comidaSel, N_COMIDAS);
  for (int i = 0; i < 3; i++) desenharComida(topo + i, cxs[i], 24, 0);
  display.drawRoundRect(cxs[comidaSel - topo] - 20, 3, 40, 40, 4, SSD1306_WHITE);
  textoCentro(NOME_COMIDA[comidaSel], 46, 1);
  char c[8]; snprintf(c, sizeof(c), "%d/%d", comidaSel + 1, N_COMIDAS);
  display.setTextSize(1); display.setCursor(0, 46); display.print(c);
  // barra de barriga
  display.setCursor(0, 56); display.print("FOME");
  display.drawRect(30, 55, 98, 8, SSD1306_WHITE);
  int w = (int)(min(saciedade, 100.0f) / 100.0f * 94.0f);
  if (w > 0) display.fillRect(32, 57, w, 4, SSD1306_WHITE);
  if (saciedade > 100.0f && ((now / 300) % 2)) display.fillRect(32, 57, 94, 4, SSD1306_WHITE);   // barrigao: pisca
  display.display();
}

// ----- animacao de comer -----
void atualizarComendo(uint32_t now) {
  uint32_t t = now - inicioTela;
  if (recusando) {
    if (t > 1700) voltarHome(now);
    return;
  }
  if (mordidas < 3 && t >= 1000 + 800 * (uint32_t)mordidas) {
    mordidas++;
    if (comidaTipo >= 7) sfx3(260, 40, 340, 40, 430, 55); else sfx2(520, 35, 380, 45);
    for (int i = 0; i < 4; i++) spawnPart(100, 36, random(-20, 10), random(-25, 5), (uint8_t)(comidaTipo >= 7 ? 4 : random(2)));
  }
  atualizarParts(90.0f);
  atualizarCoracoes();
  if (t >= 3500) {
    saciedade += GANHO_SACI[comidaTipo];
    felicidade += GANHO_FELIZ[comidaTipo];
    if (saciedade > SACI_MAX) saciedade = SACI_MAX;
    if (felicidade > 100) felicidade = 100;
    for (int i = 0; i < 4; i++) spawnCoracao();
    voltarHome(now);
    brilhoAte = now + 2500;
    if (comidaTipo == 8 || saciedade > 120.0f) sfx3(130, 90, 100, 120, 80, 170);   // arroto!
    else                                        sfx3(N_C5, 80, N_E5, 80, N_G5, 180);
  }
}

void desenharComendo(uint32_t now) {
  uint32_t t = now - inicioTela;
  int animX = (t / 30 > 10) ? 10 : (int)(t / 30);
  Expressao e = EXP_NORMAL;
  bool abrindo = false;
  if (recusando) {
    animX = ((now / 90) % 2) ? 3 : -3;
    e = EXP_NAO;
  } else {
    for (int k = 0; k < 3; k++) {
      uint32_t tb = 1000 + 800 * k;
      if (mordidas == k && t + 300 >= tb) abrindo = true;
    }
    if (abrindo)          e = EXP_FELIZ;
    else if (mordidas > 0) e = EXP_MASTIGA;
  }
  bx = POS_X + animX; by = POS_Y;
  display.clearDisplay();
  desenharBicho(e, now);
  int fx = abrindo ? 109 : 112;
  desenharComida(comidaTipo, fx, 36 + (((now / 250) % 2) ? 1 : 0), mordidas);
  if (recusando) textoCentro("CHEIO!", 1, 1);
  desenharParts();
  desenharCoracoes();
  display.display();
}

// ============================================================
//  FESTA
// ============================================================
void atualizarFesta(uint32_t now) {
  if (btnB.curto || btnA.longo) { pararSom(); voltarHome(now); return; }
  felicidade = min(100.0f, felicidade + 6.0f * dt);
  if (now >= proxConfete) {
    spawnPart(random(0, OLED_W), -2, random(-12, 13), random(15, 41), (uint8_t)random(3));
    proxConfete = now + 70;
  }
  atualizarParts(8.0f);
  for (auto &b : baloes) {
    b.y -= b.vy * dt;
    if (b.y < -14) { b.y = 70 + random(0, 20); b.vy = random(14, 27); }
  }
  bool inv = (((now - inicioTela) % 1600) < 120);
  if (inv != invertido) { display.invertDisplay(inv); invertido = inv; }
}

void desenharFesta(uint32_t now) {
  display.clearDisplay();
  // baloes
  for (auto &b : baloes) {
    int x = (int)(b.x + sinf(b.y / 12.0f) * 2.0f), y = (int)b.y;
    if (b.cheio) { display.fillCircle(x, y, 5, SSD1306_WHITE); display.drawPixel(x - 2, y - 2, SSD1306_BLACK); }
    else           display.drawCircle(x, y, 5, SSD1306_WHITE);
    display.fillTriangle(x - 1, y + 7, x + 1, y + 7, x, y + 5, SSD1306_WHITE);
    display.drawLine(x, y + 7, x + (int)(sinf(b.y / 6.0f) * 3.0f), y + 17, SSD1306_WHITE);
  }
  // brilhos
  for (int i = 0; i < 4; i++) {
    if (((now / 150) + i) % 3 == 0) {
      int sx = (i < 2) ? 30 + i * 4 : 96 + (i - 2) * 4, sy = (i % 2) ? 48 : 10;
      display.drawFastHLine(sx - 2, sy, 5, SSD1306_WHITE);
      display.drawFastVLine(sx, sy - 2, 5, SSD1306_WHITE);
    }
  }
  // bichinho dancando
  bx = POS_X + (int)roundf(5.0f * sinf(now / 260.0f));
  by = POS_Y;
  desenharBicho((((now / 1500) % 3) == 2) ? EXP_AMOR : EXP_FELIZ, now);
  // chapeu de festa
  display.fillTriangle(45 + bx, 4 + by, 60 + bx, 4 + by, 52 + bx, -3 + by, SSD1306_WHITE);
  display.drawFastHLine(48 + bx, 1 + by, 9, SSD1306_BLACK);
  display.fillRect(51 + bx, -5 + by, 3, 2, SSD1306_WHITE);
  desenharParts();
  display.display();
}

// ============================================================
//  BANHO  (esfregue o sensor touch = espuma)
// ============================================================
void iniciarBanho(uint32_t now) {
  tela = T_BANHO; inicioTela = now; banhoInicio = now; proxBolha = now;
  banhoFase = 0; espuma = 0; banhoAvisou = false; banhoPronto = false; banhoDicaAte = now + 3000;
  limparParts();
  for (auto &b : bolhas) { b.x = random(31, 78); b.y = random(2, 58); b.r = random(3, 6); }
  sfx2(700, 50, 1000, 70);
}

void atualizarBanho(uint32_t now) {
  if (btnA.longo) { pararSom(); voltarHome(now); return; }

  if (banhoFase == 0) {
    if (toqueEvt) {                                   // cada toque/esfregada
      espuma += 4.0f;
      sfx1(1100 + random(0, 700), 18);
      for (int i = 0; i < 2; i++)
        spawnPart(POS_X + random(30, 78), POS_Y + random(8, 55), random(-8, 9), random(-30, -10), 3);
    }
    if (toqueEstavel) {                               // segurando tambem faz espuma
      espuma += 9.0f * dt;
      felicidade = min(100.0f, felicidade + 3.0f * dt);
      if (now >= proxBolha) {
        spawnPart(POS_X + random(30, 78), POS_Y + random(8, 55), random(-8, 9), random(-30, -10), 3);
        proxBolha = now + 140;
      }
    }
    if (espuma > 100.0f) espuma = 100.0f;
    if (espuma >= 25.0f && !banhoPronto) { banhoPronto = true; banhoDicaAte = now + 2500; }
    if (espuma >= 100.0f && !banhoAvisou) { banhoAvisou = true; banhoDicaAte = now + 2500; sfx3(N_E5, 70, N_G5, 70, N_C6, 160); }
    if (btnB.curto && espuma >= 25.0f) {              // enxaguar
      banhoFase = 1; banhoInicio = now; banhoDicaAte = now + 2300; limparParts();
      TOCAR(MEL_CHUVEIRO, true);
    }
  } else {
    uint32_t t = now - banhoInicio;
    espuma = 100.0f * (1.0f - t / 2200.0f);
    if (espuma < 0) espuma = 0;
    if (now >= proxBolha) {
      for (int i = 0; i < 3; i++) spawnPart(POS_X + random(25, 85), -2, random(-3, 4), random(60, 100), 4);
      proxBolha = now + 50;
    }
    if (t >= 2200) {                                  // limpinho!
      pararSom();
      felicidade = min(100.0f, felicidade + 15.0f);
      voltarHome(now);
      brilhoAte = now + 3000;
      for (int i = 0; i < 5; i++) spawnCoracao();
      TOCAR(MEL_VITORIA, false);
      return;
    }
  }
  atualizarParts(0.0f);
}

void desenharBanho(uint32_t now) {
  bool esfregando = (banhoFase == 0 && toqueEstavel);
  bx = POS_X + (esfregando ? (((now / 60) % 2) ? 2 : -2) : 0);
  by = POS_Y;
  display.clearDisplay();
  desenharBicho((esfregando || banhoFase == 1) ? EXP_FELIZ : EXP_NORMAL, now);

  int n = (int)(espuma / 100.0f * N_BOLHAS + 0.5f);   // espuma sobre o corpo
  for (int i = 0; i < n; i++) {
    display.fillCircle(bolhas[i].x + bx, bolhas[i].y + by, bolhas[i].r, SSD1306_BLACK);
    display.drawCircle(bolhas[i].x + bx, bolhas[i].y + by, bolhas[i].r, SSD1306_WHITE);
  }
  desenharParts();

  if (now < banhoDicaAte) {                           // faixa de instrucao (so por alguns segundos)
    display.fillRect(0, 0, 117, 9, SSD1306_BLACK);
    if (banhoFase == 1)       textoCentro("ENXAGUANDO...", 1, 1);
    else if (espuma < 25.0f)  textoCentro("ESFREGUE O SENSOR!", 1, 1);
    else                      textoCentro("B = ENXAGUAR", 1, 1);
  }
  if (banhoFase == 0 && espuma >= 25.0f && ((now / 400) % 2)) {   // "B" piscando = pode enxaguar
    display.setTextSize(1); display.setTextColor(SSD1306_WHITE);
    display.setCursor(120, 0); display.print('B');
  } else {
    display.drawCircle(122, 4, 2, SSD1306_WHITE);     // medidor de espuma
  }
  display.drawRect(118, 12, 9, 50, SSD1306_WHITE);
  int h = (int)(espuma / 100.0f * 46.0f);
  if (h > 0) display.fillRect(120, 60 - h, 5, h, SSD1306_WHITE);
  display.display();
}

// ============================================================
//  TV  (o desenho animado fica em tv_frames.h)
// ============================================================
void iniciarTV(uint32_t now) {
  tela = T_TV; inicioTela = now; tvInicio = now; tvCanal = 0; tvCanalDesde = 0;
  sfx3(1800, 30, 2400, 30, 3000, 60);
}

void atualizarTV(uint32_t now) {
  if (btnA.longo) { pararSom(); voltarHome(now); return; }
  if (btnB.curto) {
    tvCanal = (tvCanal + 1) % 2; tvCanalDesde = now;
    sfx3(2600, 25, 1500, 25, 2200, 40);
  }
  if (now - inicioTela > 800) felicidade = min(100.0f, felicidade + 1.5f * dt);
}

void desenharTV(uint32_t now) {
  display.clearDisplay();
  bx = -30; by = ((now / 900) % 2) ? 2 : 1;           // bichinho de lado, olhando a TV
  desenharBicho(EXP_TV, now);

  display.drawRoundRect(50, 6, 78, 48, 5, SSD1306_WHITE);                 // aparelho
  display.drawRoundRect(51, 7, 76, 46, 4, SSD1306_WHITE);
  display.drawRect(52, 8, 74, 42, SSD1306_WHITE);                         // moldura da tela
  display.drawLine(84, 6, 76, 0, SSD1306_WHITE);                          // antenas
  display.drawLine(94, 6, 102, 1, SSD1306_WHITE);
  display.fillRect(58, 51, 3, 2, SSD1306_WHITE);                          // botoes
  display.fillRect(66, 51, 3, 2, SSD1306_WHITE);
  display.drawFastHLine(106, 50, 16, SSD1306_WHITE);                      // alto-falante
  display.drawFastHLine(106, 52, 16, SSD1306_WHITE);
  display.fillRect(58, 54, 8, 3, SSD1306_WHITE);                          // pes
  display.fillRect(112, 54, 8, 3, SSD1306_WHITE);

  bool chuvisco = (now - tvInicio < 500) || (tvCanalDesde && (now - tvCanalDesde < 300));
  if (chuvisco) {
    for (int i = 0; i < 170; i++) display.drawPixel(random(53, 125), random(9, 49), SSD1306_WHITE);
  } else if (tvCanal == 0) {
    uint16_t q = ((now - tvInicio) / TV_MS) % TV_N;
    display.drawBitmap(53 + (72 - TV_W) / 2, 9 + (40 - TV_H) / 2, TV_FRAMES[q], TV_W, TV_H, SSD1306_WHITE);
  } else {                                                                // canal 2: barras
    int off = (now / 70) % 16;
    for (int x = 53 - off; x < 125; x += 16) {
      int x0 = max(x, 53), x1 = min(x + 7, 124);
      if (x1 >= x0) display.fillRect(x0, 9, x1 - x0 + 1, 40, SSD1306_WHITE);
    }
    display.fillRect(63, 23, 52, 12, SSD1306_BLACK);
    textoCentroX("CANAL 2", 89, 26, 1);
  }
  display.display();
}

// ============================================================
//  GALERIA (desenhos das criancas, em galeria.h)
// ============================================================
void iniciarGaleria(uint32_t now) {
  tela = T_GALERIA; inicioTela = now; galeriaIdx = 0; galeriaAuto = false;
  galeriaLegendaAte = now + 2500; galeriaDicaAte = now + 2500; galeriaProx = 0;
  sfx3(N_C5, 60, N_E5, 60, N_G5, 100);
}

void galeriaIr(uint32_t now, int passo) {
  galeriaIdx = (galeriaIdx + GALERIA_N + passo) % GALERIA_N;
  galeriaLegendaAte = now + 1200; galeriaDicaAte = 0;
  sfx1(passo > 0 ? 1300 : 1000, 25);
}

void atualizarGaleria(uint32_t now) {
  if (btnA.longo) { pararSom(); voltarHome(now); return; }
  if (btnA.curto) { galeriaIr(now, -1); galeriaProx = now + 3500; }
  if (btnB.curto) { galeriaIr(now, +1); galeriaProx = now + 3500; }
  if (toqueEvt) {
    galeriaAuto = !galeriaAuto;
    galeriaProx = now + 3000; galeriaLegendaAte = now + 1200; galeriaDicaAte = 0;
    sfx2(galeriaAuto ? 900 : 700, 40, galeriaAuto ? 1300 : 500, 60);
  }
  if (galeriaAuto && now >= galeriaProx) { galeriaIr(now, +1); galeriaProx = now + 3000; }
}

void desenharGaleria(uint32_t now) {
  memcpy_P(display.getBuffer(), GALERIA[galeriaIdx], 1024);
  if (now < galeriaLegendaAte) {
    display.fillRect(0, 55, OLED_W, 9, SSD1306_BLACK);
    display.setTextSize(1); display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 56);   display.print("< A");
    display.setCursor(104, 56); display.print("B >");
    char c[16];
    if (now < galeriaDicaAte) snprintf(c, sizeof(c), "seg.A=sair");
    else if (galeriaAuto)     snprintf(c, sizeof(c), "%d/%d AUTO", galeriaIdx + 1, GALERIA_N);
    else                      snprintf(c, sizeof(c), "%d/%d", galeriaIdx + 1, GALERIA_N);
    textoCentro(c, 56, 1);
  }
  display.display();
}

// ============================================================
//  GENIUS
// ============================================================
#define MAX_SEQ 60
const uint16_t TOM_PAD[3] = { 330, 440, 554 };
const char     LETRA_PAD[3] = { 'A', 'T', 'B' };
uint8_t      seq[MAX_SEQ];
uint8_t      nivel = 1, idxMostra = 0, idxJogador = 0;
GeniusEstado gEstado = G_INTRO;
int8_t       padAceso = -1;
uint32_t     padApagaEm = 0, gTempo = 0, gLimite = 0;
bool         luzMostra = false, acertoSom = false;

uint16_t duracaoPasso() {
  int d = 500 - 30 * (nivel - 1);
  return d < 170 ? 170 : d;
}
void acenderPad(int p, uint16_t ms, uint32_t now) {
  padAceso = p; padApagaEm = now + ms;
  sfx1(TOM_PAD[p], ms);
}
void genius_novoJogo(uint32_t now) {
  nivel = 1; seq[0] = random(3);
  gEstado = G_MOSTRA; idxMostra = 0; luzMostra = false; padAceso = -1;
  gTempo = now + 700;
}
void iniciarGenius(uint32_t now) {
  tela = T_GENIUS; inicioTela = now; gEstado = G_INTRO; padAceso = -1;
  TOCAR(MEL_INICIO, false);
}
void genius_erro(uint32_t now) {
  gEstado = G_ERRO; padAceso = -1; gTempo = now;
  felicidade = min(100.0f, felicidade + 5.0f);
  uint8_t pontos = nivel - 1;
  if (pontos > recGenius) {
    recGenius = pontos;
    prefs.putUChar("genius", recGenius);
    TOCAR(MEL_RECORDE, false);
  } else {
    TOCAR(MEL_ERRO, false);
  }
}
int8_t padPressionado() {
  if (btnA.desceu) return 0;
  if (toqueEvt)    return 1;
  if (btnB.desceu) return 2;
  return -1;
}
void atualizarGenius(uint32_t now) {
  if (padAceso >= 0 && now >= padApagaEm) padAceso = -1;

  switch (gEstado) {
    case G_INTRO:
      if (padPressionado() >= 0) genius_novoJogo(now);
      break;

    case G_MOSTRA:
      if (!luzMostra) {
        if (now >= gTempo) {
          uint16_t d = duracaoPasso();
          acenderPad(seq[idxMostra], d, now);
          luzMostra = true; gTempo = now + d;
        }
      } else if (now >= gTempo) {
        luzMostra = false; padAceso = -1;
        idxMostra++;
        gTempo = now + duracaoPasso() / 3 + 60;
        if (idxMostra >= nivel) {
          gEstado = G_JOGA; idxJogador = 0; gLimite = now + 6000;
          gTempo = now;
        }
      }
      break;

    case G_JOGA: {
      int8_t p = padPressionado();
      if (p >= 0) {
        acenderPad(p, 220, now);
        if (p == seq[idxJogador]) {
          idxJogador++;
          gLimite = now + 6000;
          if (idxJogador >= nivel) {
            gEstado = G_ACERTO; gTempo = now + 380; acertoSom = false;
          }
        } else {
          genius_erro(now);
        }
      } else if (now >= gLimite) {
        genius_erro(now);                         // demorou demais
      }
      break;
    }

    case G_ACERTO:
      if (!acertoSom && now >= gTempo) {
        acertoSom = true;
        sfx2(988, 70, 1319, 120);
        gTempo = now + 900;
      } else if (acertoSom && now >= gTempo) {
        nivel++;
        if (nivel > MAX_SEQ) { nivel = MAX_SEQ; genius_erro(now); break; }   // zerou o jogo!
        seq[nivel - 1] = random(3);
        gEstado = G_MOSTRA; idxMostra = 0; luzMostra = false; gTempo = now + 300;
      }
      break;

    case G_ERRO:
      if ((now - gTempo) > 600) {
        if (btnB.desceu || toqueEvt) genius_novoJogo(now);
        else if (btnA.curto) { pararSom(); abrirJogos(now); }
      }
      break;
  }
}

void desenharPadGenius(int i, bool aceso) {
  int x = 4 + i * 42, y = 14, w = 36, h = 34;
  char s[2] = { LETRA_PAD[i], 0 };
  if (aceso) {
    display.fillRoundRect(x, y, w, h, 5, SSD1306_WHITE);
    display.setTextColor(SSD1306_BLACK);
  } else {
    display.drawRoundRect(x, y, w, h, 5, SSD1306_WHITE);
    display.setTextColor(SSD1306_WHITE);
  }
  display.setTextSize(2);
  display.setCursor(x + w / 2 - 6, y + h / 2 - 7);
  display.print(s);
  display.setTextColor(SSD1306_WHITE);
}

void desenharGenius(uint32_t now) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  if (gEstado == G_INTRO) {
    textoCentro("GENIUS", 2, 2);
    textoCentro("Repita a sequencia", 22, 1);
    textoCentro("A = esq  TOQUE = meio", 33, 1);
    textoCentro("B = direita", 42, 1);
    if ((now / 500) % 2) textoCentro("aperte para comecar", 54, 1);
    display.display();
    return;
  }

  display.setTextSize(1);
  display.setCursor(0, 0);   display.print("NIVEL "); display.print(nivel);
  char r[12]; snprintf(r, sizeof(r), "REC %d", recGenius);
  textoCentroX(r, 106, 0, 1);

  for (int i = 0; i < 3; i++) desenharPadGenius(i, padAceso == i);

  if (gEstado == G_MOSTRA)       textoCentro("OBSERVE...", 54, 1);
  else if (gEstado == G_JOGA)    textoCentro("SUA VEZ!", 54, 1);
  else if (gEstado == G_ACERTO)  textoCentro("BOA!", 54, 1);

  if (gEstado == G_ERRO) {
    display.fillRect(8, 12, 112, 42, SSD1306_BLACK);
    display.drawRect(8, 12, 112, 42, SSD1306_WHITE);
    textoCentro("ERROU!", 16, 2);
    char s[24];
    snprintf(s, sizeof(s), "Rodadas: %d  Rec: %d", nivel - 1, recGenius);
    textoCentro(s, 34, 1);
    textoCentro("B/toque=outra  A=menu", 44, 1);
  }
  display.display();
}

// ============================================================
//  FLAPPY BIRD
// ============================================================
#define BIRD_X     26
#define BIRD_W     8
#define BIRD_H     6
#define CANO_W     12
#define N_CANOS    3
#define CHAO_Y     62
const float GRAVIDADE = 520.0f;
const float PULO      = -155.0f;
const float VEL_MAX_QUEDA = 220.0f;
const int   ESPACO_CANOS = 58;

Cano         canos[N_CANOS];
float        fy = 28, fvy = 0;
uint16_t     fPontos = 0;
FlappyEstado fEstado = F_PRONTO;
uint32_t     fMorreuEm = 0, fAsaAte = 0;
float        chaoScroll = 0;

int alturaVao() { return fPontos >= 15 ? 21 : (fPontos >= 8 ? 23 : 25); }
float velCanos() { float v = 45.0f + 2.0f * fPontos; return v > 80.0f ? 80.0f : v; }
int sorteiaVao() {
  int gap = alturaVao();
  return random(8, CHAO_Y - gap - 8);
}
void flappy_reset(uint32_t now) {
  fy = 28; fvy = 0; fPontos = 0; fEstado = F_PRONTO; chaoScroll = 0;
  for (int i = 0; i < N_CANOS; i++) {
    canos[i].x = OLED_W + 30 + i * ESPACO_CANOS;
    canos[i].gapY = sorteiaVao();
    canos[i].pontuou = false;
  }
  inicioTela = now;
}
void iniciarFlappy(uint32_t now) {
  tela = T_FLAPPY;
  flappy_reset(now);
  TOCAR(MEL_INICIO, false);
}
void flappy_bater(uint32_t now) {
  fvy = PULO; fAsaAte = now + 120;
  sfx2(520, 18, 820, 25);
}
void flappy_morrer(uint32_t now) {
  fEstado = F_MORREU; fMorreuEm = now;
  felicidade = min(100.0f, felicidade + 5.0f);
  if (fPontos > recFlappy) {
    recFlappy = fPontos;
    prefs.putUShort("flappy", recFlappy);
    TOCAR(MEL_RECORDE, false);
  } else {
    sfx3(500, 70, 330, 90, 160, 260);
  }
}
void atualizarFlappy(uint32_t now) {
  bool bate = btnB.desceu || toqueEvt;

  if (fEstado == F_PRONTO) {
    fy = 28 + 3.0f * sinf(now / 180.0f);
    if (bate && (now - inicioTela) > 250) { fEstado = F_JOGANDO; flappy_bater(now); }
    return;
  }
  if (fEstado == F_MORREU) {
    if ((now - fMorreuEm) > 700) {
      if (bate) flappy_reset(now);
      else if (btnA.curto) { pararSom(); abrirJogos(now); }
    }
    return;
  }

  // ---- jogando ----
  if (bate) flappy_bater(now);
  fvy += GRAVIDADE * dt;
  if (fvy > VEL_MAX_QUEDA) fvy = VEL_MAX_QUEDA;
  fy += fvy * dt;
  if (fy < 0) { fy = 0; if (fvy < 0) fvy = 0; }
  if (fy + BIRD_H >= CHAO_Y) { fy = CHAO_Y - BIRD_H; flappy_morrer(now); return; }

  float v = velCanos();
  chaoScroll += v * dt;
  float maxX = 0;
  for (int i = 0; i < N_CANOS; i++) if (canos[i].x > maxX) maxX = canos[i].x;

  int gap = alturaVao();
  for (int i = 0; i < N_CANOS; i++) {
    Cano &c = canos[i];
    c.x -= v * dt;
    if (c.x < -CANO_W - 2) {
      c.x = maxX + ESPACO_CANOS; maxX = c.x;
      c.gapY = sorteiaVao(); c.pontuou = false;
    }
    if (!c.pontuou && c.x + CANO_W < BIRD_X) {
      c.pontuou = true; fPontos++;
      sfx1(1200, 50);
    }
    // colisao (caixa do passaro um pouco menor que o desenho)
    float bl = BIRD_X + 1, br = BIRD_X + BIRD_W - 1;
    float bt = fy + 1,     bb = fy + BIRD_H - 1;
    if (br > c.x && bl < c.x + CANO_W) {
      if (bt < c.gapY || bb > c.gapY + gap) { flappy_morrer(now); return; }
    }
  }
}

void desenharCano(const Cano &c, int gap) {
  int x = (int)c.x;
  int topoH = c.gapY;
  int baixoY = c.gapY + gap;
  display.fillRect(x, 0, CANO_W, topoH, SSD1306_WHITE);                    // cano de cima
  display.fillRect(x - 1, topoH - 4, CANO_W + 2, 4, SSD1306_WHITE);
  display.drawFastVLine(x + 3, 0, topoH - 4, SSD1306_BLACK);
  display.fillRect(x, baixoY, CANO_W, CHAO_Y - baixoY, SSD1306_WHITE);    // cano de baixo
  display.fillRect(x - 1, baixoY, CANO_W + 2, 4, SSD1306_WHITE);
  display.drawFastVLine(x + 3, baixoY + 4, CHAO_Y - baixoY - 4, SSD1306_BLACK);
}

void desenharFlappy(uint32_t now) {
  display.clearDisplay();
  int gap = alturaVao();
  for (int i = 0; i < N_CANOS; i++) {
    if (canos[i].x < OLED_W && canos[i].x > -CANO_W - 2) desenharCano(canos[i], gap);
  }
  display.drawFastHLine(0, CHAO_Y, OLED_W, SSD1306_WHITE);                 // chao
  int off = (int)chaoScroll % 8;
  for (int x = -off; x < OLED_W; x += 8) display.drawPixel(x, CHAO_Y + 2, SSD1306_WHITE);

  bool asa = (fEstado == F_JOGANDO) ? (now < fAsaAte) : ((now / 200) % 2);
  passaro(BIRD_X, (int)fy, asa);

  if (fEstado == F_PRONTO) {
    display.fillRect(10, 4, 108, 12, SSD1306_BLACK);
    textoCentro("B / TOQUE = voar", 6, 1);
  } else {
    char s[8]; snprintf(s, sizeof(s), "%u", fPontos);
    int w = strlen(s) * 12;
    display.fillRect((OLED_W - w) / 2 - 2, 0, w + 4, 17, SSD1306_BLACK);
    textoCentro(s, 1, 2);
  }

  if (fEstado == F_MORREU) {
    display.fillRect(10, 14, 108, 38, SSD1306_BLACK);
    display.drawRect(10, 14, 108, 38, SSD1306_WHITE);
    textoCentro("FIM DE JOGO", 18, 1);
    char s[24]; snprintf(s, sizeof(s), "Pontos %u   Rec %u", fPontos, recFlappy);
    textoCentro(s, 29, 1);
    textoCentro("B/toque=outra A=menu", 40, 1);
  }
  display.display();
}

// ============================================================
//  DORMIR  (apaga a luz e toca uma cantiga de ninar)
// ============================================================
// "Brahms" (dominio publico)
const Nota MEL_NINAR[] PROGMEM = {
  {N_E4,320},{N_E4,320},{N_G4,640},{N_E4,320},{N_E4,320},{N_G4,640},
  {N_E4,320},{N_G4,320},{N_C5,480},{N_B4,320},{N_A4,320},{N_A4,320},{N_G4,800}
};
uint8_t  dormirFase = 0;             // 0 deitando, 1 dormindo (tela fraquinha), 2 escuro
uint32_t dormirProxRonco = 0;

void iniciarDormir(uint32_t now) {
  tela = T_DORMIR; inicioTela = now; dormirFase = 0; dormirProxRonco = now + 6000;
  limparParts();
  TOCAR(MEL_NINAR, false);
}

void acordarDormir(uint32_t now) {
  uint32_t dormiu = now - inicioTela;
  display.dim(false);
  pararSom();
  voltarHome(now);
  estado = ST_ACORDANDO; inicioEstado = now; estadoAte = now + 1800;
  if (dormiu > 6000) felicidade = min(100.0f, felicidade + 10.0f);        // dormiu bem
  sfx3(400, 120, 300, 160, 520, 200);                                      // bocejo
}

void atualizarDormir(uint32_t now) {
  uint32_t t = now - inicioTela;
  bool acorda = toqueEvt || btnA.curto || btnA.longo || btnB.curto || btnB.longo;
  if (t > 800 && acorda) { acordarDormir(now); return; }
  if (t > 3500 && dormirFase == 0) { dormirFase = 1; display.dim(true); }  // luz baixa
  if (t > 16000 && dormirFase == 1) dormirFase = 2;                        // escuro total
  felicidade = min(100.0f, felicidade + 1.0f * dt);
  if (dormirFase == 1 && now >= dormirProxRonco && !melAtual) { sfx2(160, 260, 120, 330); dormirProxRonco = now + 4500; }
}

void desenharDormir(uint32_t now) {
  uint32_t t = now - inicioTela;
  display.clearDisplay();
  if (dormirFase == 2) {                       // luz apagada: so um "z" bem discreto
    if ((now / 1000) % 5 == 0) {
      display.setTextSize(1); display.setTextColor(SSD1306_WHITE);
      display.setCursor(120, 56); display.print('z');
    }
    display.display();
    return;
  }
  bx = POS_X; by = POS_Y + (((now / 1800) % 2) ? 0 : 1);
  desenharBicho(t < 1800 ? EXP_SONOLENTO : EXP_DORMINDO, now);
  display.fillTriangle(bx + 44, by + 5, bx + 63, by + 5, bx + 74, by + 17, SSD1306_WHITE);   // gorro de dormir
  display.fillCircle(bx + 75, by + 19, 3, SSD1306_WHITE);
  display.fillCircle(14, 14, 8, SSD1306_WHITE);                            // lua
  display.fillCircle(19, 11, 7, SSD1306_BLACK);
  for (int i = 0; i < 3; i++) {                                            // estrelas piscando
    if (((now / 500) + i) % 3 == 0) continue;
    int sx = (i == 0) ? 30 : (i == 1) ? 8 : 26, sy = (i == 0) ? 8 : (i == 1) ? 38 : 50;
    display.drawFastHLine(sx - 2, sy, 5, SSD1306_WHITE);
    display.drawFastVLine(sx, sy - 2, 5, SSD1306_WHITE);
  }
  desenharZzz(now);
  display.display();
}

// ============================================================
//  JOGOS NOVOS: PEGA, PULA e COBRA
// ============================================================
// pontos + recorde (guarda na memoria). Devolve true se bateu o recorde
bool jogoRecorde(uint16_t pontos, uint16_t &rec, const char* chave) {
  felicidade = min(100.0f, felicidade + 5.0f);
  if (pontos > rec) { rec = pontos; prefs.putUShort(chave, rec); TOCAR(MEL_RECORDE, false); return true; }
  TOCAR(MEL_ERRO, false);
  return false;
}
void caixaFimJogo(uint16_t pontos, uint16_t rec) {
  display.fillRect(10, 14, 108, 38, SSD1306_BLACK);
  display.drawRect(10, 14, 108, 38, SSD1306_WHITE);
  textoCentro("FIM DE JOGO", 18, 1);
  char s[24]; snprintf(s, sizeof(s), "Pontos %u   Rec %u", pontos, rec);
  textoCentro(s, 29, 1);
  textoCentro("B/toque=outra A=menu", 40, 1);
}
bool jogoAcao() { return btnA.desceu || btnB.desceu || toqueEvt; }

// ----------------- PEGA (pegue a comida, fuja das bombas) -----------------
#define N_QUEDAS 5
#define PG_Y     50
Queda      quedas[N_QUEDAS];
JogoEstado pgEstado = J_PRONTO;
float      pgX = 57;
uint16_t   pgPontos = 0;
int8_t     pgVidas = 3;
uint32_t   pgProx = 0, pgFimEm = 0, pgBocaAte = 0;

float    pgVel() { float v = 30.0f + 2.5f * pgPontos; return v > 85.0f ? 85.0f : v; }
uint16_t pgIntervalo() { int d = 950 - 25 * (int)pgPontos; return d < 380 ? 380 : d; }
void pgReset(uint32_t now) {
  pgX = 57; pgPontos = 0; pgVidas = 3; pgEstado = J_PRONTO; inicioTela = now; pgProx = now + 800;
  for (auto &q : quedas) q.ativo = false;
}
void iniciarPega(uint32_t now) {
  tela = T_PEGA; pgReset(now);
  TOCAR(MEL_INICIO, false);
}
void pgPerdeVida(uint32_t now) {
  pgVidas--;
  if (pgVidas <= 0) { pgEstado = J_FIM; pgFimEm = now; jogoRecorde(pgPontos, recPega, "pega"); }
  else sfx2(300, 90, 200, 140);
}
void atualizarPega(uint32_t now) {
  if (pgEstado == J_PRONTO) {
    if ((now - inicioTela) > 250 && jogoAcao()) { pgEstado = J_JOGANDO; pgProx = now + 500; sfx1(900, 60); }
    return;
  }
  if (pgEstado == J_FIM) {
    if ((now - pgFimEm) > 700) {
      if (btnB.desceu || toqueEvt) pgReset(now);
      else if (btnA.curto) { pararSom(); abrirJogos(now); }
    }
    return;
  }
  if (btnA.estavel) pgX -= 75.0f * dt;
  if (btnB.estavel) pgX += 75.0f * dt;
  if (pgX < 0) pgX = 0;
  if (pgX > 114) pgX = 114;

  if (now >= pgProx) {
    for (auto &q : quedas) {
      if (q.ativo) continue;
      q.ativo = true; q.x = random(0, 120); q.y = -8;
      q.tipo = (pgPontos >= 3 && random(100) < 22) ? 3 : random(3);
      break;
    }
    pgProx = now + pgIntervalo() + random(0, 250);
  }
  float v = pgVel();
  for (auto &q : quedas) {
    if (!q.ativo) continue;
    q.y += v * dt;
    bool sobre = (q.x + 8 > pgX - 1) && (q.x < pgX + 15);
    if (q.y + 8 >= PG_Y + 1 && q.y <= PG_Y + 8 && sobre) {
      q.ativo = false;
      if (q.tipo == 3) { sfx3(200, 80, 120, 120, 80, 200); pgPerdeVida(now); if (pgEstado == J_FIM) return; }
      else { pgPontos++; pgBocaAte = now + 200; sfx2(1000, 30, 1500, 40); }
    } else if (q.y > 63) {
      q.ativo = false;
      if (q.tipo != 3) { pgPerdeVida(now); if (pgEstado == J_FIM) return; }   // deixou a comida cair
    }
  }
}
void pgDesenharItem(const Queda &q) {
  int x = (int)q.x, y = (int)q.y;
  switch (q.tipo) {
    case 0:                                                                  // biscoito
      display.fillCircle(x + 4, y + 4, 4, SSD1306_WHITE);
      display.drawPixel(x + 3, y + 3, SSD1306_BLACK); display.drawPixel(x + 5, y + 5, SSD1306_BLACK); display.drawPixel(x + 3, y + 6, SSD1306_BLACK);
      break;
    case 1:                                                                  // pizza
      display.fillTriangle(x, y, x + 8, y, x + 4, y + 8, SSD1306_WHITE);
      display.drawPixel(x + 3, y + 2, SSD1306_BLACK); display.drawPixel(x + 5, y + 3, SSD1306_BLACK);
      break;
    case 2:                                                                  // maca
      display.fillCircle(x + 4, y + 5, 3, SSD1306_WHITE);
      display.drawLine(x + 4, y + 2, x + 6, y, SSD1306_WHITE);
      break;
    default:                                                                 // bomba
      display.fillCircle(x + 4, y + 5, 3, SSD1306_WHITE);
      display.drawLine(x + 3, y + 3, x + 5, y + 7, SSD1306_BLACK);
      display.drawLine(x + 5, y + 3, x + 3, y + 7, SSD1306_BLACK);
      display.drawLine(x + 5, y + 2, x + 7, y, SSD1306_WHITE);
      if ((millis() / 120) % 2) display.drawPixel(x + 8, y - 1, SSD1306_WHITE);
      break;
  }
}
void desenharPega(uint32_t now) {
  display.clearDisplay();
  for (auto &q : quedas) if (q.ativo) pgDesenharItem(q);
  miniPet((int)pgX, PG_Y, now < pgBocaAte, (now / 150) % 2);
  display.drawFastHLine(0, 63, OLED_W, SSD1306_WHITE);
  display.setTextSize(1); display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0); display.print(pgPontos);
  for (int i = 0; i < pgVidas; i++) coracao(112 + i * 8, 3, 1);
  if (pgEstado == J_PRONTO) {
    display.fillRect(6, 12, 116, 34, SSD1306_BLACK);
    display.drawRect(6, 12, 116, 34, SSD1306_WHITE);
    textoCentro("PEGA A COMIDA!", 16, 1);
    textoCentro("A = <   B = >", 27, 1);
    textoCentro("cuidado com bomba", 37, 1);
  } else if (pgEstado == J_FIM) caixaFimJogo(pgPontos, recPega);
  display.display();
}

// ----------------- PULA (pule os obstaculos) -----------------
#define PU_CHAO 56
#define N_OBST  3
Obst       obsts[N_OBST];
JogoEstado puEstado = J_PRONTO;
float      puY = 0, puVY = 0, puDist = 0, puNuvem = 100;
uint16_t   puPontos = 0, puUltimo = 0;
uint32_t   puFimEm = 0;

float puVel() { float v = 62.0f + puDist / 22.0f; return v > 135.0f ? 135.0f : v; }
void puNovoObst(Obst &o, float x) {
  o.x = x; o.tipo = random(3);
  if (o.tipo == 0)      { o.w = 5;  o.h = random(10, 17); }
  else if (o.tipo == 1) { o.w = random(8, 11); o.h = random(6, 9); }
  else                  { o.w = 11; o.h = random(10, 15); }
}
void puReset(uint32_t now) {
  puY = 0; puVY = 0; puDist = 0; puPontos = 0; puUltimo = 0; puEstado = J_PRONTO; inicioTela = now;
  for (int i = 0; i < N_OBST; i++) puNovoObst(obsts[i], 150 + i * 95);
}
void iniciarPula(uint32_t now) {
  tela = T_PULA; puReset(now);
  TOCAR(MEL_INICIO, false);
}
void puPula() { if (puY <= 0.01f) { puVY = 185.0f; sfx2(500, 25, 900, 40); } }
void atualizarPula(uint32_t now) {
  if (puEstado == J_PRONTO) {
    if ((now - inicioTela) > 250 && jogoAcao()) { puEstado = J_JOGANDO; puPula(); }
    return;
  }
  if (puEstado == J_FIM) {
    if ((now - puFimEm) > 700) {
      if (btnB.desceu || toqueEvt) puReset(now);
      else if (btnA.curto) { pararSom(); abrirJogos(now); }
    }
    return;
  }
  if (jogoAcao()) puPula();
  if (puY > 0 || puVY > 0) {
    puVY -= 560.0f * dt; puY += puVY * dt;
    if (puY <= 0) { puY = 0; puVY = 0; }
  }
  float v = puVel();
  puDist += v * dt; puNuvem -= 12.0f * dt; if (puNuvem < -20) puNuvem = 140;
  puPontos = (uint16_t)(puDist / 10.0f);
  if (puPontos / 10 != puUltimo / 10) sfx1(1300, 20);
  puUltimo = puPontos;
  float maxX = 0;
  for (auto &o : obsts) if (o.x > maxX) maxX = o.x;
  for (auto &o : obsts) {
    o.x -= v * dt;
    if (o.x < -14) { puNovoObst(o, maxX + random(70, 130) + v * 0.35f); maxX = o.x; }
    // colisao: tamarino (x 17..28) contra o obstaculo
    float pTopo = PU_CHAO - 13 - puY + 3, pBase = PU_CHAO - puY;
    if (28 > o.x + 1 && 17 < o.x + o.w - 1 && pBase > PU_CHAO - o.h + 1 && pTopo < PU_CHAO) {
      puEstado = J_FIM; puFimEm = now; jogoRecorde(puPontos, recPula, "pula"); return;
    }
  }
}
void desenharPula(uint32_t now) {
  display.clearDisplay();
  display.setTextSize(1); display.setTextColor(SSD1306_WHITE);
  char s[12]; snprintf(s, sizeof(s), "%u", puPontos);
  display.setCursor(OLED_W - 6 * (int)strlen(s), 0); display.print(s);
  display.setCursor(0, 0); display.print("REC "); display.print(recPula);
  int nx = (int)puNuvem;                                                   // nuvem
  display.drawFastHLine(nx + 2, 14, 10, SSD1306_WHITE); display.drawFastHLine(nx, 15, 14, SSD1306_WHITE);
  display.drawFastHLine(nx + 4, 13, 5, SSD1306_WHITE);
  display.drawFastHLine(0, PU_CHAO, OLED_W, SSD1306_WHITE);                // chao
  int off = (int)puDist % 12;
  for (int x = -off; x < OLED_W; x += 12) display.drawFastHLine(x, PU_CHAO + 4, 4, SSD1306_WHITE);
  for (auto &o : obsts) {
    int x = (int)o.x, y = PU_CHAO - o.h;
    if (x > OLED_W || x < -14) continue;
    if (o.tipo == 0) {                                                     // cacto
      display.fillRect(x + 1, y, 3, o.h, SSD1306_WHITE);
      display.fillRect(x, y + 3, 1, 4, SSD1306_WHITE); display.fillRect(x + 4, y + 4, 1, 3, SSD1306_WHITE);
    } else if (o.tipo == 1) {                                              // pedra
      display.fillRoundRect(x, y, o.w, o.h, 2, SSD1306_WHITE);
    } else {                                                               // cacto duplo
      display.fillRect(x, y, 3, o.h, SSD1306_WHITE);
      display.fillRect(x + 7, y + 3, 3, o.h - 3, SSD1306_WHITE);
      display.drawFastHLine(x + 3, y + 5, 4, SSD1306_WHITE);
    }
  }
  miniPet(16, PU_CHAO - 13 - (int)puY, puY > 0, puY > 0 ? 0 : (now / 110) % 2);
  if (puEstado == J_PRONTO) {
    display.fillRect(10, 18, 108, 22, SSD1306_BLACK);
    textoCentro("B / A / TOQUE = pular", 22, 1);
    textoCentro("e desvie de tudo!", 31, 1);
  } else if (puEstado == J_FIM) caixaFimJogo(puPontos, recPula);
  display.display();
}

// ----------------- COBRA (a cobrinha que come) -----------------
#define CB_COLS   32
#define CB_LINHAS 14
#define CB_MAX    (CB_COLS * CB_LINHAS)
#define CB_TOPO   8
uint8_t    cbX[CB_MAX], cbY[CB_MAX];
uint16_t   cbLen = 3;
uint8_t    cbDir = 0, cbFX = 0, cbFY = 0;
int8_t     cbPend = 0;
JogoEstado cbEstado = J_PRONTO;
uint32_t   cbProx = 0, cbFimEm = 0;
const int8_t CB_DX[4] = { 1, 0, -1, 0 };
const int8_t CB_DY[4] = { 0, 1, 0, -1 };

uint16_t cbIntervalo() { int d = 190 - 5 * (int)(cbLen - 3); return d < 75 ? 75 : d; }
void cbSorteiaComida() {
  for (int tent = 0; tent < 300; tent++) {
    uint8_t x = random(CB_COLS), y = random(CB_LINHAS);
    bool livre = true;
    for (uint16_t i = 0; i < cbLen; i++) if (cbX[i] == x && cbY[i] == y) { livre = false; break; }
    if (livre) { cbFX = x; cbFY = y; return; }
  }
}
void cbReset(uint32_t now) {
  cbLen = 3; cbDir = 0; cbPend = 0; cbEstado = J_PRONTO; inicioTela = now;
  for (int i = 0; i < 3; i++) { cbX[i] = CB_COLS / 2 - i; cbY[i] = CB_LINHAS / 2; }
  cbSorteiaComida();
}
void iniciarCobra(uint32_t now) {
  tela = T_COBRA; cbReset(now);
  TOCAR(MEL_INICIO, false);
}
void atualizarCobra(uint32_t now) {
  if (cbEstado == J_PRONTO) {
    if ((now - inicioTela) > 250 && jogoAcao()) { cbEstado = J_JOGANDO; cbProx = now + 300; sfx1(900, 60); }
    return;
  }
  if (cbEstado == J_FIM) {
    if ((now - cbFimEm) > 700) {
      if (btnB.desceu || toqueEvt) cbReset(now);
      else if (btnA.curto) { pararSom(); abrirJogos(now); }
    }
    return;
  }
  if (btnA.desceu) cbPend = -1;          // A vira a esquerda
  if (btnB.desceu) cbPend = +1;          // B vira a direita
  if (now < cbProx) return;
  cbProx = now + cbIntervalo();
  if (cbPend) { cbDir = (cbDir + 4 + cbPend) % 4; cbPend = 0; }

  uint8_t nx = (cbX[0] + CB_DX[cbDir] + CB_COLS) % CB_COLS;      // atravessa as paredes
  uint8_t ny = (cbY[0] + CB_DY[cbDir] + CB_LINHAS) % CB_LINHAS;
  for (uint16_t i = 0; i + 1 < cbLen; i++) {
    if (cbX[i] == nx && cbY[i] == ny) {                           // bateu em si mesma
      cbEstado = J_FIM; cbFimEm = now; jogoRecorde(cbLen - 3, recCobra, "cobra");
      return;
    }
  }
  bool come = (nx == cbFX && ny == cbFY);
  if (come && cbLen < CB_MAX) cbLen++;
  memmove(&cbX[1], &cbX[0], cbLen - 1);
  memmove(&cbY[1], &cbY[0], cbLen - 1);
  cbX[0] = nx; cbY[0] = ny;
  if (come) { cbSorteiaComida(); sfx2(1000, 30, 1400, 50); }
}
void desenharCobra(uint32_t now) {
  display.clearDisplay();
  display.setTextSize(1); display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0); display.print(cbLen - 3);
  char s[14]; snprintf(s, sizeof(s), "REC %u", recCobra);
  display.setCursor(OLED_W - 6 * (int)strlen(s), 0); display.print(s);
  display.drawFastHLine(0, 7, OLED_W, SSD1306_WHITE);
  int fx = cbFX * 4, fy = CB_TOPO + cbFY * 4;                              // comida (mais uma cruzinha)
  display.drawFastHLine(fx, fy + 1, 3, SSD1306_WHITE);
  display.drawFastVLine(fx + 1, fy, 3, SSD1306_WHITE);
  for (uint16_t i = 1; i < cbLen; i++) display.fillRect(cbX[i] * 4, CB_TOPO + cbY[i] * 4, 3, 3, SSD1306_WHITE);
  int hx = cbX[0] * 4, hy = CB_TOPO + cbY[0] * 4;                          // cabeca
  display.fillRect(hx, hy, 4, 4, SSD1306_WHITE);
  display.drawPixel(hx + 1 + (CB_DX[cbDir] > 0 ? 1 : 0), hy + 1 + (CB_DY[cbDir] > 0 ? 1 : 0), SSD1306_BLACK);
  if (cbEstado == J_PRONTO) {
    display.fillRect(10, 14, 108, 34, SSD1306_BLACK);
    display.drawRect(10, 14, 108, 34, SSD1306_WHITE);
    textoCentro("COBRINHA", 18, 1);
    textoCentro("A = vira esquerda", 28, 1);
    textoCentro("B = vira direita", 37, 1);
  } else if (cbEstado == J_FIM) caixaFimJogo(cbLen - 3, recCobra);
  display.display();
}

// ============================================================
//  TOUCH (carinho) - tela inicial
// ============================================================
void iniciarCarinho(uint32_t now) {
  estado = ST_CARINHO; inicioEstado = now; tapCount = 0; proxCoracaoCarinho = now;
}
void iniciarSusto(uint32_t now) {
  estado = ST_SURPRESO; inicioEstado = now; estadoAte = now + 700;
  sfx2(900, 40, 1300, 60);
}
void iniciarBrincar(uint32_t now) {
  estado = ST_BRINCAR; inicioEstado = now; estadoAte = now + 900;
  felicidade = min(100.0f, felicidade + 6.0f);
  for (int i = 0; i < 3; i++) spawnCoracao();
  sfx3(N_C5, 70, N_E5, 70, N_G5, 110);
}
void iniciarCocegas(uint32_t now) {
  estado = ST_COCEGAS; inicioEstado = now; estadoAte = now + 1800;
  felicidade = min(100.0f, felicidade + 4.0f);
  sfx3(N_E5, 60, N_G5, 60, N_E5, 60);
}

void aoTocar(uint32_t now) {
  if (tela == T_PONG) { pongAlternarPausa(now); return; }
  if (tela == T_FESTA) {
    for (int i = 0; i < 14; i++) spawnPart(random(0, OLED_W), random(-2, 20), random(-30, 31), random(10, 50), (uint8_t)random(3));
    return;
  }
  if (tela != T_HOME) return;
  pressStart = now; ultimaInteracao = now; tapElegivel = true;
  if (estado == ST_DORMINDO) {
    estado = ST_ACORDANDO; inicioEstado = now; estadoAte = now + 1500;
    tapElegivel = false; tapCount = 0;
  }
}

void aoSoltar(uint32_t now) {
  if (tela != T_HOME) return;
  ultimaInteracao = now;
  if (estado == ST_CARINHO) { estado = ST_IDLE; brilhoAte = now + 1500; return; }
  if (tapElegivel && (now - pressStart) < HOLD_MS) {
    if (estado == ST_COCEGAS) { estadoAte = now + 1500; return; }
    tapCount++; ultimoTapSolto = now;
    if (tapCount >= 3) { iniciarCocegas(now); tapCount = 0; }
  }
}

void lerToque(uint32_t now) {
  toqueEvt = false; toqueSoltou = false;
  bool leitura = (digitalRead(PIN_TOUCH) == TOUCH_ATIVO);
  if (leitura != toqueBruto) { toqueBruto = leitura; ultimaMudanca = now; }
  if ((now - ultimaMudanca) >= DEBOUNCE_MS && toqueEstavel != toqueBruto) {
    toqueEstavel = toqueBruto;
    if (toqueEstavel) { toqueEvt = true; if (app == APP_PET) aoTocar(now); }
    else              { toqueSoltou = true; if (app == APP_PET) aoSoltar(now); }
  }
}

// ============================================================
//  TELA INICIAL - logica e desenho
// ============================================================
void atualizarHome(uint32_t now) {
  bool algum = btnA.curto || btnB.curto || btnA.longo || btnB.longo;
  if (algum) ultimaInteracao = now;
  if (estado == ST_DORMINDO && algum) {
    estado = ST_ACORDANDO; inicioEstado = now; estadoAte = now + 1500;
  } else if (btnA.curto) { abrirMenu(now); return; }
  else if (btnB.curto)   { abrirComida(now); return; }

  // toques rapidos pendentes (1 = susto, 2 = brincar)
  if (!toqueEstavel && tapCount > 0 && (now - ultimoTapSolto) > JANELA_TAP_MS) {
    if (tapCount == 1) iniciarSusto(now); else iniciarBrincar(now);
    tapCount = 0;
  }
  // segurar = carinho
  if (toqueEstavel && estado != ST_CARINHO && estado != ST_DORMINDO && tapElegivel &&
      (now - pressStart) >= HOLD_MS) {
    iniciarCarinho(now);
  }
  if (estado == ST_CARINHO) {
    felicidade = min(100.0f, felicidade + GANHO_CARINHO * dt);
    if (now >= proxCoracaoCarinho) {
      spawnCoracao();
      proxCoracaoCarinho = now + (felicidade >= 99.5f ? 220 : 400);
    }
  }
  if ((estado == ST_SURPRESO || estado == ST_BRINCAR || estado == ST_COCEGAS || estado == ST_ACORDANDO) &&
      now >= estadoAte) estado = ST_IDLE;

  if (estado == ST_IDLE && !toqueEstavel && (now - ultimaInteracao) > SONO_APOS_MS) estado = ST_DORMINDO;

  if (now >= proxPisca) { piscaAte = now + 130; proxPisca = now + random(2000, 5000); }
  if (estado == ST_IDLE && felicidade >= 80.0f && now >= proxCoracaoIdle) {
    spawnCoracao(); proxCoracaoIdle = now + random(4000, 8000);
  }
  // barriguinha pedindo comida
  if (estado == ST_IDLE && saciedade < LIMITE_FOME && now >= proxRoncoFome) {
    sfx2(330, 120, 262, 220);
    proxRoncoFome = now + 9000;
  }
}

Expressao escolherExpressao(uint32_t now) {
  switch (estado) {
    case ST_CARINHO:   return (felicidade >= 99.5f) ? EXP_AMOR : EXP_FELIZ;
    case ST_BRINCAR:   return EXP_FELIZ;
    case ST_COCEGAS:   return EXP_COCEGAS;
    case ST_SURPRESO:  return EXP_SURPRESO;
    case ST_DORMINDO:  return EXP_DORMINDO;
    case ST_ACORDANDO: return EXP_SONOLENTO;
    default:
      if (now < brilhoAte)              return EXP_FELIZ;
      if (felicidade < 30.0f)           return EXP_TRISTE;
      if (saciedade > 115.0f)           return EXP_CHEIO;
      if (saciedade < LIMITE_FOME)      return EXP_FAME;
      if (now < piscaAte)               return EXP_PISCA;
      return EXP_NORMAL;
  }
}

void desenharHome(uint32_t now) {
  atualizarCoracoes();
  int animX = 0, animY = 0;
  switch (estado) {
    case ST_BRINCAR:  animY = -(int)roundf(4.0f * fabsf(sinf(PI * (now - inicioEstado) / 450.0f))); break;
    case ST_SURPRESO: animY = ((now - inicioEstado) < 150) ? -3 : 0; break;
    case ST_COCEGAS:  animX = ((now / 60) % 2) ? 2 : -2; animY = ((now / 110) % 2) ? -1 : 0; break;
    case ST_CARINHO:  animX = ((now / 90) % 2) ? 1 : 0; break;
    case ST_DORMINDO: animY = ((now / 1600) % 2) ? 0 : -1; break;
    default:          animY = ((now / 900) % 2) ? 0 : -1; break;
  }
  bx = POS_X + animX; by = POS_Y + animY;

  display.clearDisplay();
  Expressao e = escolherExpressao(now);
  desenharBicho(e, now);

  display.setTextColor(SSD1306_WHITE);
  if (e == EXP_SURPRESO) { display.setTextSize(2); display.setCursor(POS_X + 82, POS_Y + 8); display.print('!'); }
  if (e == EXP_COCEGAS)  { display.setTextSize(1); display.setCursor(POS_X + 78, 14); display.print(((now / 250) % 2) ? "ha ha" : "ha"); }
  if (estado == ST_DORMINDO) desenharZzz(now);
  if (e == EXP_FAME && ((now / 600) % 2)) desenharComida(0, 104, 16, 0);   // balao de pensamento: "quero comer"

  desenharCoracoes();
  desenharBarras(now);
  display.display();
}

// ============================================================
//  DECAIMENTO DAS NECESSIDADES
// ============================================================
void decaimento() {
  if (tela == T_OVO || tela == T_FESTA) return;
  float k = ((tela == T_HOME && estado == ST_DORMINDO) || tela == T_DORMIR) ? 0.25f : 1.0f;
  if (!(tela == T_HOME && estado == ST_CARINHO) && tela != T_DORMIR) felicidade -= DECAI_FELIZ * k * dt;
  saciedade -= DECAI_FOME * k * dt;
  if (saciedade > 100.0f) saciedade -= DIGESTAO * dt;      // barrigao desincha aos poucos
  if (saciedade < LIMITE_FOME) felicidade -= 0.15f * k * dt;
  if (felicidade < 0) felicidade = 0;
  if (saciedade < 0)  saciedade = 0;
}

// ============================================================
//  SETUP / LOOP
// ============================================================
void setup() {
  Serial.begin(115200);
  pinMode(PIN_TOUCH, INPUT);
  pinMode(PIN_BTN_A, INPUT_PULLUP);
  pinMode(PIN_BTN_B, INPUT_PULLUP);
  buzzerInit();
  prefs.begin("tamarino", false);
  recFlappy = prefs.getUShort("flappy", 0);
  recGenius = prefs.getUChar("genius", 0);
  recPega  = prefs.getUShort("pega", 0);
  recPula  = prefs.getUShort("pula", 0);
  recCobra = prefs.getUShort("cobra", 0);

  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println("OLED nao encontrado! Verifique SDA/SCL e o endereco I2C.");
    while (true) delay(1000);
  }
  display.clearDisplay();
  display.display();

  randomSeed(micros());
  ultimoTick = millis();
  app = APP_ESCOLHA;
  escolhaIniciar(millis());
  Serial.println("=== Tamarino v3: A = tamarino, B = olhos de robo ===");
}

void loop() {
  uint32_t now = millis();
  dt = (now - ultimoTick) / 1000.0f;
  if (dt > 0.04f) dt = 0.04f;
  ultimoTick = now;

  lerToque(now);
  lerBotao(btnA, now);
  lerBotao(btnB, now);
  atualizarSom(now);

  // voltar a tela de escolha: segurar A + B por 2 segundos
  // (nos jogos o A+B de 1 s sai do jogo primeiro; se continuar segurando, sai do programa)
  bool podeSair = (app == APP_OLHOS) ||
                  (app == APP_PET && tela != T_OVO && tela != T_PONG && tela != T_FLAPPY && tela != T_GENIUS &&
                   tela != T_PEGA && tela != T_PULA && tela != T_COBRA);
  if (podeSair && btnA.estavel && btnB.estavel) {
    if (ambosGlobal == 0) ambosGlobal = now;
    else if (now - ambosGlobal >= 2000) {
      ambosGlobal = 0; pararSom(); display.dim(false);
      if (invertido) { display.invertDisplay(false); invertido = false; }
      app = APP_ESCOLHA; escolhaIniciar(now);
      return;
    }
  } else ambosGlobal = 0;

  if (app == APP_ESCOLHA) {
    escolhaAtualizar(now);
    if (now - ultimoFrame >= FRAME_MS) { ultimoFrame = now; escolhaDesenhar(now); }
    return;
  }
  if (app == APP_OLHOS) {
    olhosAtualizar(now);
    if (now - ultimoFrame >= FRAME_MS) { ultimoFrame = now; olhosDesenhar(now); }
    return;
  }
  petLoop(now);
}

// ---------- o tamarino (bichinho) ----------
void petLoop(uint32_t now) {
  decaimento();

  // sair dos jogos: segurar A + B por 1 segundo
  if (tela == T_FLAPPY || tela == T_GENIUS || tela == T_PEGA || tela == T_PULA || tela == T_COBRA) {
    if (btnA.estavel && btnB.estavel) {
      if (ambosDesde == 0) ambosDesde = now;
      else if (now - ambosDesde >= 1000) { ambosDesde = 0; pararSom(); abrirJogos(now); }
    } else ambosDesde = 0;
  }

  switch (tela) {
    case T_OVO:
      if (btnA.curto || btnB.curto) { pararSom(); voltarHome(now); }   // pular a animacao
      break;
    case T_HOME:    atualizarHome(now);    break;
    case T_MENU:    atualizarMenu(now);    break;
    case T_COMIDA:  atualizarComida(now);  break;
    case T_COMENDO: atualizarComendo(now); break;
    case T_FESTA:   atualizarFesta(now);   break;
    case T_PONG:    atualizarPong(now);    break;
    case T_BANHO:   atualizarBanho(now);   break;
    case T_TV:      atualizarTV(now);      break;
    case T_JOGOS:   atualizarJogos(now);   break;
    case T_FLAPPY:  atualizarFlappy(now);  break;
    case T_GENIUS:  atualizarGenius(now);  break;
    case T_GALERIA: atualizarGaleria(now); break;
    case T_DORMIR:  atualizarDormir(now);  break;
    case T_PEGA:    atualizarPega(now);    break;
    case T_PULA:    atualizarPula(now);    break;
    case T_COBRA:   atualizarCobra(now);   break;
    default: break;
  }

  if (now - ultimoFrame >= FRAME_MS) {
    ultimoFrame = now;
    switch (tela) {
      case T_OVO:     atualizarDesenharOvo(now); break;
      case T_HOME:    desenharHome(now);         break;
      case T_MENU:    desenharMenu(now);         break;
      case T_COMIDA:  desenharComidaTela(now);   break;
      case T_COMENDO: desenharComendo(now);      break;
      case T_FESTA:   desenharFesta(now);        break;
      case T_PONG:    desenharPong(now);         break;
      case T_BANHO:   desenharBanho(now);        break;
      case T_TV:      desenharTV(now);           break;
      case T_JOGOS:   desenharJogos(now);        break;
      case T_FLAPPY:  desenharFlappy(now);       break;
      case T_GENIUS:  desenharGenius(now);       break;
      case T_GALERIA: desenharGaleria(now);      break;
      case T_DORMIR:  desenharDormir(now);       break;
      case T_PEGA:    desenharPega(now);         break;
      case T_PULA:    desenharPula(now);         break;
      case T_COBRA:   desenharCobra(now);        break;
    }
  }
}
