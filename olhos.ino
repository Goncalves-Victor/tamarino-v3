// ============================================================
//  OLHOS DE ROBO INTERATIVOS
//    A / B curto  = emocao anterior / proxima
//    B segurar    = alterna MODO EMOCAO <-> MODO OLHAR (A = esquerda, B = direita)
//    TOUCH        = 1 toque susto | 2 risada | 3+ tonto e bravo | segurar = carinho
// ============================================================
#define N_EM_USUARIO 8     // as que o A/B percorrem
const char* NOME_EMOCAO[N_EM_USUARIO] = { "NEUTRO", "FELIZ", "TRISTE", "BRAVO", "AMOR", "SONOLENTO", "DESCONFIADO", "SURPRESO" };

// forma dos olhos em cada emocao: largura/altura esquerdo, largura/altura direito,
// palpebra de cima (+ bravo, - triste), palpebra de baixo (feliz) e boca
const PerfilOlho PERFIL[10] = {
  { 18, 18, 18, 18,  0,  0, BC_SORRISO  },   // NEUTRO
  { 18, 18, 18, 18,  0, 10, BC_SORRISAO },   // FELIZ
  { 18, 17, 18, 17, -9,  0, BC_TRISTE   },   // TRISTE
  { 20, 16, 20, 16,  9,  0, BC_TRISTE   },   // BRAVO
  { 18, 18, 18, 18,  0,  0, BC_SORRISAO },   // AMOR (coracoes)
  { 18,  7, 18,  7,  0,  0, BC_PEQUENA  },   // SONOLENTO
  { 18, 18, 18,  8,  0,  0, BC_RETA     },   // DESCONFIADO
  { 22, 26, 22, 26,  0,  0, BC_O        },   // SURPRESO
  { 18, 18, 18, 18,  0,  0, BC_ONDA     },   // TONTO (espirais)
  { 18,  2, 18,  2,  0,  0, BC_NENHUMA  }    // DORMINDO
};
const Nota MEL_TONTO[] PROGMEM = {
  {700,50},{900,50},{600,50},{1000,50},{500,50},{1100,50},{450,60},{1200,60},{400,70},{900,90}
};

Emocao   oHumor = EM_NEUTRO, oReacao = EM_NEUTRO;
int8_t   oProxReacao = -1;
uint32_t oReacaoAte = 0, oTremeAte = 0, oBocejoAte = 0;
bool     oDormindo = false, oModoOlhar = false;
uint32_t oUltima = 0, oProxPisca = 0, oPiscaIni = 0, oProxOlhar = 0, oRotuloAte = 0, oProxRonrom = 0, oProxRonco = 0;
const char* oRotulo = "";
float    oGX = 0, oGY = 0, oAlvoX = 0, oAlvoY = 0;
float    cWL = 18, cHL = 2, cWR = 18, cHR = 2, cLid = 0, cBaixo = 0;      // valores suavizados
uint32_t oPress = 0, oUltimoTap = 0;
bool     oSegurando = false;
uint8_t  oTaps = 0;

Emocao olhosEfetiva(uint32_t now) {
  if (oDormindo) return EM_DORME;
  if (now < oReacaoAte) return oReacao;
  return oHumor;
}

void olhosSom(Emocao e) {
  switch (e) {
    case EM_FELIZ:    sfx3(880, 60, 1175, 60, 1568, 110); break;
    case EM_TRISTE:   sfx3(500, 100, 420, 120, 330, 240); break;
    case EM_BRAVO:    sfx3(180, 90, 150, 90, 120, 220);   break;
    case EM_AMOR:     sfx3(1047, 70, 1319, 70, 1568, 170); break;
    case EM_SONO:     sfx2(400, 150, 300, 280);           break;
    case EM_DESCONF:  sfx3(600, 70, 500, 50, 650, 120);   break;
    case EM_SURPRESO: sfx2(600, 40, 1800, 100);           break;
    default:          sfx2(700, 40, 900, 60);             break;
  }
}

void olhosIniciar(uint32_t now) {
  oHumor = EM_NEUTRO; oReacao = EM_NEUTRO; oReacaoAte = 0; oProxReacao = -1;
  oDormindo = false; oModoOlhar = false; oUltima = now;
  oProxPisca = now + 2200; oProxOlhar = now + 1500; oPiscaIni = 0;
  oGX = oGY = oAlvoX = oAlvoY = 0;
  cWL = cWR = 18; cHL = cHR = 2; cLid = cBaixo = 0;        // comeca de olhos fechados e abre
  oTaps = 0; oSegurando = false; oTremeAte = 0; oBocejoAte = 0;
  oRotulo = NOME_EMOCAO[0]; oRotuloAte = now + 1200;
  sfx3(600, 50, 900, 50, 1400, 100);
}

void olhosAtualizar(uint32_t now) {
  bool acorda = toqueEvt || btnA.curto || btnB.curto || btnA.longo || btnB.longo;
  if (toqueEvt || btnA.desceu || btnB.desceu || toqueEstavel) oUltima = now;

  // ---- dormindo: qualquer toque/botao acorda ----
  if (oDormindo) {
    if (acorda) {
      oDormindo = false; oUltima = now;
      oReacao = EM_SONO; oReacaoAte = now + 1500; oBocejoAte = now + 1400;
      sfx3(400, 120, 300, 160, 520, 220);                     // bocejo
    } else if (now >= oProxRonco) { sfx2(160, 260, 120, 330); oProxRonco = now + 4500; }
  } else {
    // ---- botoes ----
    if (btnB.longo) {
      oModoOlhar = !oModoOlhar;
      oRotulo = oModoOlhar ? "MODO OLHAR" : "MODO EMOCAO"; oRotuloAte = now + 1400;
      sfx3(700, 50, 1000, 50, oModoOlhar ? 1500 : 500, 90);
    } else if (!oModoOlhar) {
      if (btnA.curto) { oHumor = (Emocao)((oHumor + N_EM_USUARIO - 1) % N_EM_USUARIO); oRotulo = NOME_EMOCAO[oHumor]; oRotuloAte = now + 1200; oReacaoAte = 0; olhosSom(oHumor); }
      if (btnB.curto) { oHumor = (Emocao)((oHumor + 1) % N_EM_USUARIO);                oRotulo = NOME_EMOCAO[oHumor]; oRotuloAte = now + 1200; oReacaoAte = 0; olhosSom(oHumor); }
    }

    // ---- touch ----
    if (toqueEvt) { oPress = now; oSegurando = true; }
    if (toqueEstavel && oSegurando && (now - oPress) >= 500) {         // carinho
      oTaps = 0;
      oReacao = ((now - oPress) > 2500) ? EM_AMOR : EM_FELIZ; oReacaoAte = now + 250; oProxReacao = -1;
      if (now >= oProxRonrom) { sfx1((now - oPress) > 2500 ? 260 : 190, 70); oProxRonrom = now + 110; }
    }
    if (toqueSoltou) {
      oSegurando = false;
      if ((now - oPress) < 500) { oTaps++; oUltimoTap = now; }
    }
    if (!toqueEstavel && oTaps > 0 && (now - oUltimoTap) > 350) {
      if (oTaps == 1)      { oReacao = EM_SURPRESO; oReacaoAte = now + 900; olhosSom(EM_SURPRESO); oGY = -6; }
      else if (oTaps == 2) { oReacao = EM_FELIZ; oReacaoAte = now + 1200; oTremeAte = now + 1200; sfx3(900, 50, 1200, 50, 900, 50); }
      else                 { oReacao = EM_TONTO; oReacaoAte = now + 2200; oProxReacao = EM_BRAVO; TOCAR(MEL_TONTO, false); }
      oTaps = 0;
    }
    if (oProxReacao >= 0 && now >= oReacaoAte) {                      // depois do tonto, fica bravo
      oReacao = (Emocao)oProxReacao; oProxReacao = -1; oReacaoAte = now + 1400; olhosSom(oReacao);
    }

    // ---- olhar ----
    if (oModoOlhar && (btnA.estavel || btnB.estavel)) {
      oAlvoX = btnA.estavel ? -14 : 0; if (btnB.estavel) oAlvoX += 14;
      oAlvoY = 0; oProxOlhar = now + 800;
    } else if (now >= oProxOlhar) {
      if (random(100) < 30) { oAlvoX = 0; oAlvoY = 0; }
      else { oAlvoX = random(-14, 15); oAlvoY = random(-7, 8); }
      oProxOlhar = now + random(1200, 3500);
    }

    // ---- piscar ----
    if (now >= oProxPisca) {
      oPiscaIni = now;
      oProxPisca = (random(100) < 25) ? now + 280 : now + random(2200, 6000);   // as vezes pisca duas vezes
    }

    // ---- dormir se ninguem mexe ----
    if (now - oUltima > 40000) { oDormindo = true; oProxRonco = now + 3000; sfx2(400, 150, 300, 260); }
  }

  // ---- suaviza os valores (movimento macio) ----
  Emocao e = olhosEfetiva(now);
  const PerfilOlho &p = PERFIL[e];
  float a = 14.0f * dt; if (a > 1) a = 1;
  cWL += (p.wl - cWL) * a;  cHL += (p.hl - cHL) * a;
  cWR += (p.wr - cWR) * a;  cHR += (p.hr - cHR) * a;
  cLid += (p.lid - cLid) * a;  cBaixo += (p.baixo - cBaixo) * a;
  float g = 10.0f * dt; if (g > 1) g = 1;
  oGX += (oAlvoX - oGX) * g;  oGY += (oAlvoY - oGY) * g;
}

// um olho: retangulo arredondado + palpebras (triangulos pretos)
void olhoRobo(int cx, int cy, int w, int h, float lid, float baixo, bool esq) {
  if (w < 4) w = 4;
  if (h < 2) h = 2;
  int x = cx - w / 2, y = cy - h / 2, r = min(5, h / 2);
  display.fillRoundRect(x, y, w, h, r, SSD1306_WHITE);
  int t = (int)lid;
  if (t > h - 1) t = h - 1;
  if (t < -(h - 1)) t = -(h - 1);
  if (t > 0) {                                  // bravo: cantos de dentro baixos
    if (esq) display.fillTriangle(x - 1, y - 1, x + w, y - 1, x + w, y + t, SSD1306_BLACK);
    else     display.fillTriangle(x - 1, y - 1, x + w, y - 1, x - 1, y + t, SSD1306_BLACK);
  } else if (t < 0) {                           // triste: cantos de fora baixos
    t = -t;
    if (esq) display.fillTriangle(x - 1, y - 1, x + w, y - 1, x - 1, y + t, SSD1306_BLACK);
    else     display.fillTriangle(x - 1, y - 1, x + w, y - 1, x + w, y + t, SSD1306_BLACK);
  }
  int b = (int)baixo;
  if (b > 0) display.fillRoundRect(x - 2, y + h - b, w + 4, h, r, SSD1306_BLACK);     // feliz: pálpebra de baixo sobe
}

void olhoEspiral(int cx, int cy, float rot) {
  float px = cx, py = cy;
  for (float ang = 0.4f; ang < 12.6f; ang += 0.4f) {
    float rr = ang * 0.72f;
    float x = cx + rr * cosf(ang + rot), y = cy + rr * sinf(ang + rot);
    display.drawLine((int)px, (int)py, (int)x, (int)y, SSD1306_WHITE);
    px = x; py = y;
  }
}

void bocaRobo(uint8_t tipo, int ox, uint32_t now) {
  switch (tipo) {
    case BC_SORRISO:                                         // a boca do seu codigo
      display.drawLine(48 + ox, 48, 55 + ox, 52, SSD1306_WHITE);
      display.drawLine(55 + ox, 52, 73 + ox, 52, SSD1306_WHITE);
      display.drawLine(73 + ox, 52, 80 + ox, 48, SSD1306_WHITE);
      break;
    case BC_SORRISAO:
      for (int d = 0; d < 2; d++) {
        display.drawLine(46 + ox, 46 + d, 54 + ox, 53 + d, SSD1306_WHITE);
        display.drawLine(54 + ox, 53 + d, 74 + ox, 53 + d, SSD1306_WHITE);
        display.drawLine(74 + ox, 53 + d, 82 + ox, 46 + d, SSD1306_WHITE);
      }
      break;
    case BC_TRISTE:
      display.drawLine(48 + ox, 53, 55 + ox, 49, SSD1306_WHITE);
      display.drawLine(55 + ox, 49, 73 + ox, 49, SSD1306_WHITE);
      display.drawLine(73 + ox, 49, 80 + ox, 53, SSD1306_WHITE);
      break;
    case BC_RETA:    display.drawFastHLine(52 + ox, 51, 24, SSD1306_WHITE); break;
    case BC_O:       display.drawCircle(64 + ox, 51, 5, SSD1306_WHITE); break;
    case BC_PEQUENA: display.drawFastHLine(58 + ox, 51, 12, SSD1306_WHITE); break;
    case BC_ONDA: {
      int fase = (now / 120) % 2;
      for (int x = 48; x < 80; x += 4) {
        int y0 = 51 + ((((x / 4) + fase) % 2) ? 2 : -2), y1 = 51 + ((((x / 4) + 1 + fase) % 2) ? 2 : -2);
        display.drawLine(x + ox, y0, x + 4 + ox, y1, SSD1306_WHITE);
      }
      break;
    }
    default: break;
  }
}

void olhosDesenhar(uint32_t now) {
  Emocao e = olhosEfetiva(now);
  display.clearDisplay();

  // piscar: reduz a altura por uns instantes
  float f = 1.0f;
  uint32_t pp = now - oPiscaIni;
  if (!oDormindo && oPiscaIni && pp < 150) f = (pp < 70) ? 1.0f - 0.92f * pp / 70.0f : 0.08f + 0.92f * (pp - 70) / 80.0f;

  int tremor = (now < oTremeAte) ? (((now / 50) % 2) ? 2 : -2) : 0;
  int respira = oDormindo ? (int)(1.5f * sinf(now / 500.0f)) : 0;
  int cxL = 49 + (int)oGX + tremor, cxR = 79 + (int)oGX + tremor, cy = 29 + (int)oGY + respira;

  if (e == EM_AMOR) {
    int r = 4 + (((now / 220) % 2) ? 1 : 0);
    coracao(cxL, cy - 3, r); coracao(cxR, cy - 3, r);
  } else if (e == EM_TONTO) {
    float rot = now / 140.0f;
    olhoEspiral(cxL, cy, rot); olhoEspiral(cxR, cy, -rot);
  } else if (e == EM_DORME) {
    display.drawFastHLine(cxL - 9, cy + 3, 18, SSD1306_WHITE); display.drawFastHLine(cxL - 9, cy + 4, 18, SSD1306_WHITE);
    display.drawFastHLine(cxR - 9, cy + 3, 18, SSD1306_WHITE); display.drawFastHLine(cxR - 9, cy + 4, 18, SSD1306_WHITE);
  } else {
    olhoRobo(cxL, cy, (int)(cWL + 0.5f), (int)(cHL * f + 0.5f), cLid * f, cBaixo, true);
    olhoRobo(cxR, cy, (int)(cWR + 0.5f), (int)(cHR * f + 0.5f), cLid * f, cBaixo, false);
  }

  const PerfilOlho &p = PERFIL[e];
  if (now < oBocejoAte) display.drawCircle(64, 50, 6, SSD1306_WHITE);                 // bocejo
  else                  bocaRobo(p.boca, (int)(oGX / 3), now);

  if (oDormindo) {                                                                      // Zzz
    display.setTextColor(SSD1306_WHITE);
    for (int i = 0; i < 3; i++) {
      float t = fmodf(now / 1000.0f + i * 0.8f, 2.4f);
      display.setTextSize(t > 1.2f ? 2 : 1);
      display.setCursor(92 + (int)(t * 6), 16 - (int)(t * 5));
      display.print('z');
    }
  }
  if (now < oRotuloAte) textoCentro(oRotulo, 1, 1);
  display.display();
}
