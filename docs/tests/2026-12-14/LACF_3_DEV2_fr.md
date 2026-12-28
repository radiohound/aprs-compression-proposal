# LACF 3.0.0-dev.2 — contrôles sur ordinateur du 14 décembre 2026

[Proposition testée](../../../spec/12-lacf-3.0-dev.2.md) dérivée de la PR 3
au commit `02bbb1c`. Modèle expérimental 0 inchangé. Les deux destinations
directes d’essai sont APLRG1 et APLRT1.

## Comparaison des codecs

`make hb3-crosscheck` donne 42 contrôles Python réussis sur 42. Les références
C et Python concordent sur 559 cas d’encodage (dont 13 refus attendus),
505 cas de relais, 545 annonces de capacités et 487 cas de relais avec
vérification des informations disponibles. Les deux rejettent les 51 trames
invalides. Le décodeur C rejette les 537 trames encodées du fichier
`vectors_hb3_v1.txt`. Les sept fichiers de vecteurs dev.2 sont reproductibles
à l’octet près. Les cas limites C passent sous AddressSanitizer et UBSan.

Sur les 3 000 trames générées, le décodeur C restitue le paquet d’origine
dans tous les cas. Il refuse les 152 476 troncatures et les 24 000 ajouts
d’octets. Sur 1 243 808 inversions d’un bit, 58 915 modifient un paquet
sans provoquer de rejet. Toutes concernent le chemin, que le CRC de bout
en bout exclut. Ces trames de départ ne portaient aucun tuple RXT.
Les 1 792 relais testés conservent les octets du contenu.

## Relecture des captures

`python3 tools/hb3/check_capture.py` a comparé les octets produits en C et
Python puis la restitution TNC2. La colonne texte compte trois octets de
préfixe par paquet. Chaque ligne des fichiers compte une fois, même en cas
de répétition. Aucun tuple binaire supplémentaire n’est injecté.

| Fichier | Paquets restitués | Destination directe | Texte (octets) | LACF (octets) |
|---|---:|---:|---:|---:|
| ariege_heldout.txt | 8 062 / 8 062 | 6 856 | 603 602 | 403 340 |
| arizona_firmin_heldout.txt | 6 205 / 6 205 | 6 197 | 730 879 | 440 366 |
| arizona_old_heldout.txt | 228 / 228 | 200 | 24 431 | 13 797 |
| Total | 14 495 / 14 495 | 13 253 | 1 358 912 | 857 503 |

Les deux codecs produisent les mêmes octets. L’économie cumulée de 36,9 %
porte sur la taille des trames de ces trois fichiers. Elle ne mesure ni le
temps d’antenne ni la performance sur des stations inédites. Les captures
restent locales. Le transport littéral préserve les chemins atypiques
comme `WIDE2*2` et les doubles astérisques. Le relais de référence s’abstient
dans ces cas.

## Essais radio du 15 décembre 2026

### Deux relais successifs

Le script [`verify_air.py`](../../../verify_air.py) redécode les trois
trames de cet essai et vérifie que chaque tuple RXT reste associé à son
élément du chemin.

### Durées d’émission en SF12

Une TTGO LoRa32 V2.1 a émis chacun des trois paquets une fois par format,
sans relais, à 434,100 MHz, SF12, BW 125 kHz et CR 4/5. Les deux cartes
réceptrices ont restitué le même texte pour les trois formats.

| Paquet | Texte 01 | Natif 02 | LACF 03 | Gain 03 sur 01 | Gain 03 sur 02 |
|---|---:|---:|---:|---:|---:|
| Statut court | 29 o · 1 651 ms | 18 o · 1 323 ms | 17 o · 1 323 ms | 19,9 % | ≈ 0 % |
| Statut long | 65 o · 2 798 ms | 44 o · 2 143 ms | 35 o · 1 815 ms | 35,1 % | 15,3 % |
| Position commentée | 78 o · 3 290 ms | 47 o · 2 307 ms | 37 o · 1 979 ms | 39,8 % | 14,2 % |

Le chronomètre entourait l’appel à `radio.transmit()`, hors attente du
canal. Les durées incluent le traitement du pilote et dépassent de
4,3 à 4,9 ms le temps d’antenne calculé. Les gains sont calculés à partir
des mesures en microsecondes.
