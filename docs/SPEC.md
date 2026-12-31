# Confound, comportement de la v0.2

## Touches

Do2 = note MIDI 48 (convention Live et Logic), déplaçable par octaves avec First key.

| Octave | Répétition | 8 premières touches | 4 dernières |
| --- | --- | --- | --- |
| 48–59 | 1/4 | temps 1, 1.5, 2 … 4.5 | Low-pass, High-pass, Gate, Fade |
| 60–71 | 1/8 | idem | idem |
| 72–83 | 1/16 | idem | idem |
| 84–95 | 1/32 | idem | idem |
| 96–107 | 1/64 | idem | idem |

- Une touche joue le **dernier passage** de ce temps de la mesure. S'il est en cours, elle répète ce qui arrive ; s'il n'a pas encore été entendu depuis le départ du transport ou un déplacement dans le morceau, elle répète à partir de maintenant.
- Le retour d'une boucle de mesures entières n'est pas un déplacement : le dernier passage peut dater du tour précédent. Il faut que l'hôte annonce sa boucle. Une boucle d'une autre longueur compte comme un déplacement.
- La dernière touche enfoncée gagne. Quand on la relâche, celle tenue avant reprend.
- Une note en avance de moins de 0,06 temps vise le temps qui vient.
- Transport arrêté : la mesure tourne seule au tempo de l'hôte.

## Formes

Les quatre dernières touches répètent le temps 1. Length donne la durée de l'évolution, une mesure par défaut ; la valeur d'arrivée est ensuite gardée.

| Touche | Début | Fin |
| --- | --- | --- |
| Low-pass | 20 kHz | 15 Hz, 12 dB par octave, résonance de 3,8 dB |
| High-pass | 15 Hz | 20 kHz, même pente, même résonance |
| Gate | 51 % de chaque répétition, constant | |
| Fade | 0 dB | −20 dB |

Depth réduit la course des filtres, en échelle logarithmique.

## Réglages

La table fait foi : `engine/Settings.h`. Feel, Quantize (identifiant `grid`), First key, Length, Depth, Resonance, Gate, Fade to, Smooth, Mix, Output, Bypass.

Quantize, 1/16 par défaut, ramène le début et la fin d'un geste à la ligne la plus proche :

- touche en avance : elle attend la ligne, le pad est cerclé de bleu, et ce qui jouait continue ;
- touche en retard (jusqu'à 55 % du pas) : elle joue tout de suite, à l'endroit où elle en serait si elle était partie à l'heure ;
- relâchement : même règle, avec un pas de durée au minimum. Une tape brève s'entend donc toujours, et deux touches enchaînées ne laissent pas passer de son direct.

Off suit exactement les notes.

## Pas encore là

Maintien (latch), presets utilisateur, VoiceOver sur les pads.
