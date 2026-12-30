# Μηχανή ήχου

- `lemus/`: το SH-101 synth board του [Lemus](https://github.com/lemus-dev/lemus) (commit 7575df4, AGPL-3.0), όπως το βελτίωσε
  για ταχύτητα η [CreativeCave](https://github.com/photogeen/maschine-vst-soho-101) (commit 657316c, 0.1.2).
- `onex1/engine.h`: του [Mono-101](https://github.com/sd88me/mpc-vst-mono101) (sd88me, AGPL-3.0), από το ίδιο πακέτο.

Αλλαγές Prisma Audio (Δεκ 2026):
- `voice_keys.h`: `setPortaOff` (η γραμμή PORTA OFF όσο τρέχει το arpeggio).
- `engine.h`: οι νότες περνούν από το `Source/Player.h` (arpeggio, sequencer), ρολόι από LFO ή host, `setWheels`.
- `osc_circuit.cpp/.h`: το MOD του μοχλού ήταν διακόπτης (άνοιγε από τη μέση)· τώρα ο mod wheel ορίζει το βάθος ομαλά.
