// ============================================================
//  TELA DE ESCOLHA  (aparece quando o ESP liga)
//    A = TAMARINO      B = OLHOS DE ROBO
//    Para voltar aqui: segurar A + B por 2 segundos
// ============================================================
uint32_t escolhaDesde = 0;

void escolhaIniciar(uint32_t now) {
  escolhaDesde = now;
  display.dim(false);
  sfx3(N_C5, 70, N_E5, 70, N_G5, 150);
}

void escolhaAtualizar(uint32_t now) {
  if (now - escolhaDesde < 400) return;           // ignora o resto do aperto anterior
  if (btnA.curto) {
    pararSom();
    app = APP_PET;
    if (!petIniciado) { petIniciado = true; iniciarOvo(now); }   // primeira vez: o ovo choca
    else voltarHome(now);                                          // depois: volta de onde parou
  } else if (btnB.curto) {
    pararSom();
    app = APP_OLHOS;
    olhosIniciar(now);
  }
}

void escolhaDesenhar(uint32_t now) {
  display.clearDisplay();

  // ---- esquerda: carinha do tamarino ----
  bool pisca = ((now / 250) % 14) == 0;
  display.drawRoundRect(17, 14, 30, 24, 7, SSD1306_WHITE);
  display.fillRect(19, 9, 5, 6, SSD1306_WHITE);                 // orelhas
  display.fillRect(40, 9, 5, 6, SSD1306_WHITE);
  display.fillRect(25, pisca ? 26 : 22, 4, pisca ? 2 : 6, SSD1306_WHITE);   // olhos
  display.fillRect(35, pisca ? 26 : 22, 4, pisca ? 2 : 6, SSD1306_WHITE);
  display.drawLine(27, 31, 30, 33, SSD1306_WHITE);               // sorriso
  display.drawFastHLine(30, 33, 5, SSD1306_WHITE);
  display.drawLine(34, 33, 37, 31, SSD1306_WHITE);

  // ---- direita: olhos de robo ----
  bool pisca2 = ((now / 250) % 11) == 0;
  int h = pisca2 ? 3 : 15, y = pisca2 ? 21 : 14;
  display.fillRoundRect(79, y, 13, h, 3, SSD1306_WHITE);
  display.fillRoundRect(100, y, 13, h, 3, SSD1306_WHITE);
  display.drawLine(84, 36, 89, 39, SSD1306_WHITE);
  display.drawLine(89, 39, 103, 39, SSD1306_WHITE);
  display.drawLine(103, 39, 108, 36, SSD1306_WHITE);

  // ---- divisoria e nomes ----
  for (int yy = 4; yy < 46; yy += 4) display.drawFastVLine(64, yy, 2, SSD1306_WHITE);
  textoCentroX("A:TAMARINO", 32, 50, 1);
  textoCentroX("B:OLHOS", 96, 50, 1);
  display.display();
}
