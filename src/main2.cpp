// =============================================================================
//  main2.cpp - Filtro digital passa-baixa em tempo real (sinal lido do ADC)
// -----------------------------------------------------------------------------
//  Roteiro (repetido a cada amostra, 100 vezes por segundo):
//    1. Le o ADC no GPIO34 e converte a leitura para volts -> x[n]
//    2. Filtra essa amostra com um passa-baixa IIR (biquads em cascata) -> y[n]
//       O filtro deixa passar 10 Hz e atenua 40 Hz (o mesmo do main1.cpp).
//    3. Envia x e y pela serial (LasecPlot / Teleplot)
//  No simulador (pasta LasecSimul):
//    - filto_aliasing0.lsproj: senos ligados direto no ADC, SEM filtro analogico.
//      O tom de 110 Hz, amostrado a 100 Hz, aparece como 10 Hz (aliasing) e o
//      filtro digital nao consegue mais separa-lo do tom de 10 Hz verdadeiro.
//    - filto_aliasing.lsproj: um passa-baixa analogico (anti-aliasing) antes do
//      ADC remove o 110 Hz antes da amostragem.
// =============================================================================
#include <Arduino.h>
#include "services/wserial.h"  // envio de graficos pela serial
#include "dsps_biquad.h"       // esp-dsp: filtro IIR de 2a ordem (biquad)

// ---------- Parametros da aquisicao ----------
constexpr int      pinoADC = 34;           // GPIO34: entrada analogica (so entrada)
constexpr float    fs      = 100.0f;       // frequencia de amostragem [Hz]
constexpr uint32_t Ts_us   = 1000000 / fs; // periodo de amostragem [us] (10 ms)

// ---------- Coeficientes do filtro ----------
// Butterworth passa-baixa de 4a ordem, corte em 20 Hz, fs = 100 Hz (2 biquads).
// Cada linha e um biquad {b0, b1, b2, a1, a2} (a0 = 1), que calcula:
//   y[n] = b0*x[n] + b1*x[n-1] + b2*x[n-2] - a1*y[n-1] - a2*y[n-2]
float biquads_df2t[2][5] = {
    {4.658290664e-02f, 9.316581327e-02f, 4.658290664e-02f, -3.289756774e-01f, 6.458765492e-02f},
    {1.000000000e+00f, 2.000000000e+00f, 1.000000000e+00f, -4.531195207e-01f, 4.663255708e-01f},
};
constexpr int NUM_BIQUADS = sizeof(biquads_df2t) / sizeof(biquads_df2t[0]);  // = numero de linhas

// Memoria de cada biquad (as amostras passadas). Fica FORA do loop() porque precisa
// sobreviver de uma amostra para a proxima; comeca zerada.
float w[NUM_BIQUADS][2];

uint32_t tAnterior = 0;  // instante da ultima amostra [us]

void setup() {
    wserial.begin(115200);                       // mesma velocidade do monitor_speed do platformio.ini
    analogReadResolution(12);                    // leitura de 0 a 4095
    analogSetPinAttenuation(pinoADC, ADC_11db);  // faixa de entrada de 0 a ~3,3 V
    delay(1000);
    tAnterior = micros();
}

void loop() {
    wserial.update();                         // mantem a serial atendida
    if (micros() - tAnterior < Ts_us) return; // ainda nao passaram 10 ms: nada a fazer
    tAnterior += Ts_us;                       // proxima amostra exatamente 10 ms depois

    // 1. x[n] em volts: a leitura vai de 0 (0 V) a 4095 (3,3 V)
    float x = analogRead(pinoADC) * 3.3f / 4095.0f;

    // 2. y[n]: a amostra passa por todos os biquads, um depois do outro (cascata)
    float y = x;
    for (int k = 0; k < NUM_BIQUADS; k++) {
        dsps_biquad_f32(&y, &y, 1, biquads_df2t[k], w[k]);  // y = biquad_k(y), uma amostra
    }

    // 3. Graficos
    wserial.plot("x", x, "V");
    wserial.plot("y", y, "V");
}
