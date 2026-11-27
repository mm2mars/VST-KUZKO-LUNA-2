# Kuzko Luna

Multi-effet atmosphérique VST3 pour voix d'ambiance et ad-libs (cloud rap, ambient vocal pads).

## Chaîne de traitement

1. **Distance / Filter** : passe-haut 150 → 400 Hz et passe-bas 8 → 3 kHz (plus de distance = plus de brouillard)
2. **Pitch / Detune** : de -12 à 0 demi-ton, avec dérive LFO de ±8 cents décorrélée gauche/droite. À 0 st l'étage est transparent.
3. **Delay ping-pong tape** : sync BPM (1/16, 1/8, 1/8D, 1/4, 1/4T, 1/2, 1 Bar) ou 50 → 1500 ms. Feedback filtré et soft-clippé.
4. **Reverb cloud / shimmer** : FDN 8 lignes modulées. Sync BPM (1, 2, 4, 8 mesures) ou 2 → 20 s. Le shimmer réinjecte l'octave supérieure.
5. **Ducking** : détecteur d'enveloppe sur l'entrée sèche, réduction de la queue de 0 à 24 dB, release 450 ms.
6. **Dry/Wet** à puissance constante. En send, mettre 100 %.

Le BPM et la signature rythmique viennent du DAW (`AudioPlayHead`). Sans tempo, repli sur le dernier BPM connu (120 au départ).
Les changements de tempo font glisser le temps de delay et le decay (lissage), sans clic.

## Compiler

Local : `cmake -S . -B build -G "Visual Studio 17 2022" -A x64` puis `cmake --build build --config Release`.
Ajouter `-DKUZKO_COPY_AFTER_BUILD=ON` pour copier le VST3 dans le dossier système (VS lancé en administrateur).

GitHub : chaque push lance le workflow `Build Kuzko Luna` (tests DSP + compilation Windows). Le VST3 est dans les artifacts de l'exécution.

## Tests DSP

`g++ -std=c++17 -O2 -ISource tests/dsp_tests.cpp -o dsp_tests && ./dsp_tests`
