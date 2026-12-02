// =============================================================================
//  main1.cpp - Filtro digital passa-baixa em tempo real (sinal simulado)
// -----------------------------------------------------------------------------
//  Roteiro (repetido a cada amostra, 100 vezes por segundo):
//    1. Calcula uma amostra do sinal de teste x[n] = sen(10 Hz) + sen(40 Hz)
//    2. Filtra essa amostra com um passa-baixa IIR (biquads em cascata) -> y[n]
//       O filtro deixa passar 10 Hz e atenua 40 Hz.
//    3. Envia x e y pela serial (LasecPlot / Teleplot)
//  E a versao sem hardware do main2.cpp: o filtro e o mesmo, mas aqui o sinal
//  e calculado no proprio ESP32 em vez de lido do ADC.
// =============================================================================
#include <Arduino.h>
#include "services/wserial.h"  // envio de graficos pela serial
#include "dsps_biquad.h"       // esp-dsp: filtro IIR de 2a ordem (biquad)

// ---------- Parametros do sinal ----------
constexpr float    fs    = 100.0f;      // frequencia de amostragem [Hz]
constexpr uint32_t Ts_us = 1000000 / fs; // periodo de amostragem [us] (10 ms)
constexpr float    f1    = 10.0f;       // tom abaixo do corte -> deve passar
constexpr float    f2    = 40.0f;       // tom acima do corte  -> deve ser atenuado

// ---------- Coeficientes do filtro ----------
// Butterworth passa-baixa de 4a ordem, corte em 20 Hz, fs = 100 Hz (2 biquads).
// Cada linha e um biquad {b0, b1, b2, a1, a2} (a0 = 1), que calcula:
//   y[n] = b0*x[n] + b1*x[n-1] + b2*x[n-2] - a1*y[n-1] - a2*y[n-2]
// float biquads_df2t[2][5] = {
//     {4.658290664e-02f, 9.316581327e-02f, 4.658290664e-02f, -3.289756774e-01f, 6.458765492e-02f},
//     {1.000000000e+00f, 2.000000000e+00f, 1.000000000e+00f, -4.531195207e-01f, 4.663255708e-01f},
// };

float biquads_df2t[2][5] = {
    {5.166065094e-02f, 1.033213019e-01f, 5.166065094e-02f, -2.846059140e-01f, 5.828870303e-02f},
    {1.000000000e+00f, 2.000000000e+00f, 1.000000000e+00f, -3.930048457e-01f, 4.613631273e-01f},
};

constexpr int NUM_BIQUADS = sizeof(biquads_df2t) / sizeof(biquads_df2t[0]);  // = numero de linhas

// Memoria de cada biquad (as amostras passadas). Fica FORA do loop() porque precisa
// sobreviver de uma amostra para a proxima; comeca zerada.
float w[NUM_BIQUADS][2];

uint32_t n = 0;          // indice da amostra (0, 1, 2, ...)
uint32_t tAnterior = 0;  // instante da ultima amostra [us]

void setup() {
    wserial.begin(115200);  // mesma velocidade do monitor_speed do platformio.ini
    delay(1000);
    tAnterior = micros();
}

void loop() {
    wserial.update();                         // mantem a serial atendida
    if (micros() - tAnterior < Ts_us) return; // ainda nao passaram 10 ms: nada a fazer
    tAnterior += Ts_us;                       // proxima amostra exatamente 10 ms depois

    // 1. x[n] = sen(2*pi*f1*n/fs) + sen(2*pi*f2*n/fs)
    float x = sinf(2 * PI * f1 * n / fs) + sinf(2 * PI * f2 * n / fs);
    n++;

    // 2. y[n]: a amostra passa por todos os biquads, um depois do outro (cascata)
    float y = x;
    for (int k = 0; k < NUM_BIQUADS; k++) {
        dsps_biquad_f32(&y, &y, 1, biquads_df2t[k], w[k]);  // y = biquad_k(y), uma amostra
    }

    // 3. Graficos: x deve mostrar os dois tons somados; y, praticamente so o de 10 Hz
    wserial.plot("x", x, "V");
    wserial.plot("y", y, "V");
}
