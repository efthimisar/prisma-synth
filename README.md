# Prisma Synth (Prisma Audio)

Πολυφωνικό synth έξι φωνών, VST3 για Mac με Apple Silicon.

- Ήχος: έξι φωνές με το μοντέλο κυκλώματος του SH-101 από το [Lemus](https://github.com/lemus-dev/lemus), όπως το πήρε το SOHO-101
  (με τις επιταχύνσεις του [SOHO-101 της CreativeCave](https://github.com/photogeen/maschine-vst-soho-101) και δουλειά από το
  [Mono-101](https://github.com/sd88me/mpc-vst-mono101)).
- WAVE: θόρυβος ή ένα δικό σου αρχείο, που περνά από το ίδιο φίλτρο και envelope.
- Sequencer έως 16 βήματα, 24 ήχοι, δικά σου presets.
- Παράθυρο στο Mac και τέσσερις σελίδες για το S88 (μέσω Flow).

## Φάκελοι
- Waves: `~/Music/Prisma Audio/Prisma Synth/Waves` (όσο είναι άδειος, το SELECT δείχνει τα waves του Wave Drum)
- Presets: `~/Music/Prisma Audio/Prisma Synth/Presets`

Στο C4 ένα αρχείο παίζει στο δικό του ύψος. Αρχεία κάτω από 4096 δείγματα παίζουν ως ένας κύκλος.

## Δοκιμές
`cmake -B build -DPRISMA_TESTS=ON`, μετά `engine_test` και `prisma_test <φάκελος>`. Οι εικόνες του S88 φτιάχνονται με το `make_art <repo>`.

## Άδεια
AGPL-3.0 (βλ. `LICENSE`). Γραμματοσειρά Carlito (OFL). Το «SH-101» είναι σήμα της Roland· το έργο δεν συνδέεται με τη Roland.
