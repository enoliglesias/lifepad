/* Every text the screens show, in English and Spanish. Plain data, no UI code. */
#ifndef LIFEPAD_TEXT_H
#define LIFEPAD_TEXT_H

#include <stdbool.h>

#include "lifepad/settings.h"

/* X(id, English, Spanish). Formats take the same conversions in the same order in both languages; where a count
 * changes the word there is a text for 1 (_ONE) and one for the rest (_MANY). The sources are UTF-8. */
#define LP_TEXT_LIST(X)                                                                                              \
    /* Shared */                                                                                                     \
    X(LP_TEXT_PLAYER_N, "Player %u", "Jugador %u")                                                                   \
    X(LP_TEXT_BACK, "Back", "Atrás")                                                                                 \
    X(LP_TEXT_DONE, "Done", "Hecho")                                                                                 \
    X(LP_TEXT_CLOSE, "Close", "Cerrar")                                                                              \
    X(LP_TEXT_CANCEL, "Cancel", "Cancelar")                                                                          \
    X(LP_TEXT_ADD, "Add", "Añadir")                                                                                  \
    X(LP_TEXT_APPLY, "Apply", "Aplicar")                                                                             \
    X(LP_TEXT_UNDO, "Undo", "Deshacer")                                                                              \
    X(LP_TEXT_RESUME, "Resume", "Continuar")                                                                         \
    X(LP_TEXT_TAP_AGAIN, "Tap again", "Toca otra vez")                                                               \
    X(LP_TEXT_EDIT, "Edit", "Editar")                                                                                \
    X(LP_TEXT_NEVER, "Never", "Nunca")                                                                               \
    X(LP_TEXT_MAIN_MENU, "Main menu", "Menú principal")                                                              \
    X(LP_TEXT_STANDARD, "Standard", "Standard")                                                                      \
    X(LP_TEXT_COMMANDER, "Commander", "Commander")                                                                   \
    X(LP_TEXT_BEST_OF_THREE, "Best of three", "Al mejor de tres")                                                    \
    X(LP_TEXT_PLAYERS, "Players", "Jugadores")                                                                       \
    X(LP_TEXT_DICE, "Dice", "Dados")                                                                                 \
    X(LP_TEXT_COIN, "Coin", "Moneda")                                                                                \
    X(LP_TEXT_SUMMARY, "Summary", "Resumen")                                                                         \
    X(LP_TEXT_MONARCH, "Monarch", "Monarca")                                                                         \
    X(LP_TEXT_HISTORY, "History", "Historial")                                                                       \
    X(LP_TEXT_EXTRA_TURN, "Extra turn", "Turno extra")                                                               \
    X(LP_TEXT_LEAVE_GAME, "Leave game", "Abandonar")                                                                 \
    X(LP_TEXT_CONCEDED, "Conceded", "Se rindió")                                                                     \
    X(LP_TEXT_LOST, "Lost", "Perdió")                                                                                \
    X(LP_TEXT_LOST_ANOTHER_WAY, "Lost another way", "Perdió de otra forma")                                          \
    X(LP_TEXT_WINNER, "Winner", "Ganador")                                                                           \
    X(LP_TEXT_WINS, "%s wins", "Gana %s")                                                                            \
    X(LP_TEXT_DRAW_A_CARD, "Draw a card", "Roba una carta")                                                          \
    X(LP_TEXT_LIFE, "Life", "Vida")                                                                                  \
    X(LP_TEXT_POISON, "Poison", "Veneno")                                                                            \
    X(LP_TEXT_LIFE_N_ONE, "%d life", "%d vida")                                                                      \
    X(LP_TEXT_LIFE_N_MANY, "%d life", "%d vidas")                                                                    \
    X(LP_TEXT_AVERAGE_TURN, "Average turn", "Turno medio")                                                           \
    X(LP_TEXT_LAST_GAME, "Last game", "Última partida")                                                              \
    /* Boot and the brand */                                                                                         \
    X(LP_TEXT_BOOT_TAGLINE, "LIFE COUNTER · v%s", "CONTADOR DE VIDAS · v%s")                                         \
    /* Main menu */                                                                                                  \
    X(LP_TEXT_PAGE_PLAY, "Play", "Jugar")                                                                            \
    X(LP_TEXT_PAGE_LAYOUT, "Layout", "Disposición")                                                                  \
    X(LP_TEXT_PAGE_RECORDS, "Records", "Récords")                                                                    \
    X(LP_TEXT_PAGE_SETTINGS, "Settings", "Ajustes")                                                                  \
    X(LP_TEXT_GO_TO, "Go to", "Ir a")                                                                                \
    X(LP_TEXT_MATCH_WON_SUB, "%s won the match %u-%u · %s", "%s ganó el duelo %u-%u · %s")                           \
    X(LP_TEXT_NO_WINNER, "No winner", "Sin ganador")                                                                 \
    X(LP_TEXT_SEAT_WON, "%s won", "Ganó %s")                                                                         \
    X(LP_TEXT_RESUME_GAME, "Resume game", "Continuar partida")                                                       \
    X(LP_TEXT_RESUME_MATCH_SUB, "Best of 3 · game %u · turn %u", "Al mejor de 3 · partida %u · turno %u")            \
    X(LP_TEXT_RESUME_SUB, "%s · %u players · turn %u", "%s · %u jugadores · turno %u")                               \
    X(LP_TEXT_START_NEW_GAME, "Start new game", "Empezar otra partida")                                              \
    X(LP_TEXT_START_GAME, "Start game", "Empezar partida")                                                           \
    X(LP_TEXT_FORMAT, "Format", "Formato")                                                                           \
    X(LP_TEXT_FORMAT_SUB_FIXED, "%d life · %u players", "%d vidas · %u jugadores")                                   \
    X(LP_TEXT_FORMAT_SUB_RANGE, "%d life · %u-%u players", "%d vidas · %u-%u jugadores")                             \
    X(LP_TEXT_MATCH_SWITCH, "Best of 3", "Duelo")                                                                    \
    X(LP_TEXT_MATCH_SWITCH_SUB, "Match play", "Al mejor de 3")                                                       \
    X(LP_TEXT_FACE_TO_FACE, "Face to face", "Enfrente")                                                              \
    X(LP_TEXT_AROUND, "Around", "Alrededor")                                                                         \
    X(LP_TEXT_SAME_SIDE, "Same side", "Juntos")                                                                      \
    X(LP_TEXT_ACROSS_THE_TABLE, "Across the table", "Uno a cada lado")                                               \
    X(LP_TEXT_TOP_ROW_FLIPPED, "Top row flipped", "Arriba girados")                                                  \
    X(LP_TEXT_SIDE_BY_SIDE, "Side by side", "Del mismo lado")                                                        \
    X(LP_TEXT_ALL_UPRIGHT, "All upright", "Todos derechos")                                                          \
    X(LP_TEXT_TWO_PLAYERS, "2 players", "2 jugadores")                                                               \
    X(LP_TEXT_THREE_FOUR_PLAYERS, "3-4 players", "3-4 jugadores")                                                    \
    X(LP_TEXT_NAMES_AND_COLORS, "Names and colors", "Nombres y colores")                                             \
    X(LP_TEXT_TABLE, "Table", "Mesa")                                                                                \
    X(LP_TEXT_GAME_RULES, "Game rules", "Reglas")                                                                    \
    X(LP_TEXT_GAME_RULES_SUB, "Poison, commander", "Veneno, comandante")                                             \
    X(LP_TEXT_DISPLAY, "Display", "Pantalla")                                                                        \
    X(LP_TEXT_ABOUT, "About", "Acerca de")                                                                           \
    X(LP_TEXT_TABLE_SUB, "Step %u · timer %s", "Paso %u · reloj %s")                                                 \
    X(LP_TEXT_ON, "on", "sí")                                                                                        \
    X(LP_TEXT_OFF, "off", "no")                                                                                      \
    X(LP_TEXT_DISPLAY_SUB_NO_SLEEP, "%u %% · never sleeps", "%u %% · no se apaga")                                   \
    X(LP_TEXT_DISPLAY_SUB, "%u %% · sleep %u min", "%u %% · apagar %u min")                                          \
    X(LP_TEXT_DEVICE, "Device", "Dispositivo")                                                                       \
    /* Table */                                                                                                      \
    X(LP_TEXT_HOLD_TO_BRING_BACK, "Hold to bring back", "Mantén para volver")                                        \
    X(LP_TEXT_TAP_TO_KEEP_PLAYING, "Tap to keep playing", "Toca para seguir jugando")                                \
    X(LP_TEXT_POISON_N, "%u poison", "%u veneno")                                                                    \
    X(LP_TEXT_DAMAGE_FROM, "%u from %s", "%u de %s")                                                                 \
    X(LP_TEXT_DUE_MONARCH, "MONARCH", "MONARCA")                                                                     \
    X(LP_TEXT_DUE_UPKEEP, "UPKEEP", "MANTENIMIENTO")                                                                 \
    X(LP_TEXT_DUE_END_STEP, "END STEP", "PASO FINAL")                                                                \
    X(LP_TEXT_DUE_COUNT, "%s · %u of %u", "%s · %u de %u")                                                           \
    X(LP_TEXT_APPLY_LOSE, "Apply −%u", "Aplicar −%u")                                                                \
    X(LP_TEXT_APPLY_GAIN, "Apply +%u", "Aplicar +%u")                                                                \
    X(LP_TEXT_OK, "OK", "OK")                                                                                        \
    X(LP_TEXT_SKIP, "Skip", "Saltar")                                                                                \
    X(LP_TEXT_OUT_BANNER, "OUT", "FUERA")                                                                            \
    X(LP_TEXT_TAX_CHIP, "TAX", "TAX")                                                                                \
    X(LP_TEXT_TURN_CAPTION, "TURN", "TURNO")                                                                         \
    X(LP_TEXT_REMOVE, "Remove", "Quitar")                                                                            \
    X(LP_TEXT_GIVE, "Give", "Dar")                                                                                   \
    /* Game menu, counters, summary, detail and winner card */                                                       \
    X(LP_TEXT_RESTART, "Restart", "Reiniciar")                                                                       \
    X(LP_TEXT_GAME, "Game", "Partida")                                                                               \
    X(LP_TEXT_TURN, "Turn", "Turno")                                                                                 \
    X(LP_TEXT_FIRST_PLAYER, "First player", "Quién empieza")                                                         \
    X(LP_TEXT_DRAIN, "Drain", "Drenar")                                                                              \
    X(LP_TEXT_COMMANDER_TAX_SHORT, "Commander tax", "Impuesto")                                                      \
    X(LP_TEXT_RESET_COUNTER, "Reset", "A cero")                                                                      \
    X(LP_TEXT_COMMANDER_DAMAGE_TAKEN, "Commander damage taken", "Daño de comandante recibido")                       \
    X(LP_TEXT_COUNTERS_TITLE, "%s · counters", "%s · contadores")                                                    \
    X(LP_TEXT_FROM_SEAT, "From %s", "De %s")                                                                         \
    X(LP_TEXT_ROUND_NO_LIFE, "Round %u · no life left", "Ronda %u · sin vida")                                       \
    X(LP_TEXT_ROUND_POISON, "Round %u · poison", "Ronda %u · veneno")                                                \
    X(LP_TEXT_ROUND_COMMANDER, "Round %u · %s's commander", "Ronda %u · comandante de %s")                           \
    X(LP_TEXT_ROUND_CONCEDED, "Round %u · conceded", "Ronda %u · se rindió")                                         \
    X(LP_TEXT_ROUND_LOST, "Round %u · lost", "Ronda %u · perdió")                                                    \
    X(LP_TEXT_ROUND_N, "Round %u", "Ronda %u")                                                                       \
    X(LP_TEXT_SUMMARY_HEAD_ONE, "%s · %u round ·", "%s · %u ronda ·")                                                \
    X(LP_TEXT_SUMMARY_HEAD_MANY, "%s · %u rounds ·", "%s · %u rondas ·")                                             \
    X(LP_TEXT_GAME_OF, "game %u of %u", "partida %u de %u")                                                          \
    X(LP_TEXT_IN_PROGRESS, "in progress", "en curso")                                                                \
    X(LP_TEXT_NO_WINNER_LOWER, "no winner", "sin ganador")                                                           \
    X(LP_TEXT_WINS_MATCH_SCORE, "%s wins the match %u-%u", "%s gana el duelo %u-%u")                                 \
    X(LP_TEXT_WINS_MATCH_DOT, "%s wins · match %u-%u", "Gana %s · duelo %u-%u")                                      \
    X(LP_TEXT_WINNER_TAG, "WINNER", "GANADOR")                                                                       \
    X(LP_TEXT_OUT_ROUND_TAG, "OUT R%u", "FUERA R%u")                                                                 \
    X(LP_TEXT_LIFE_AND_DAMAGE, "−%u / +%u life · cmd %u dealt", "−%u / +%u vidas · cmd %u")                          \
    X(LP_TEXT_LIFE_LOST_GAINED_N, "−%u / +%u life", "−%u / +%u vidas")                                               \
    X(LP_TEXT_TURNS_AVG_ONE, "%u turn · %s avg", "%u turno · media %s")                                              \
    X(LP_TEXT_TURNS_AVG_MANY, "%u turns · %s avg", "%u turnos · media %s")                                           \
    X(LP_TEXT_END_GAME, "End game", "Terminar")                                                                      \
    X(LP_TEXT_REMATCH, "Rematch", "Revancha")                                                                        \
    X(LP_TEXT_NEW_MATCH, "New match", "Nuevo duelo")                                                                 \
    X(LP_TEXT_NEXT_GAME, "Next game", "Siguiente partida")                                                           \
    X(LP_TEXT_TURNS, "Turns", "Turnos")                                                                              \
    X(LP_TEXT_TIME_IN_TURNS, "Time in turns", "Tiempo en turnos")                                                    \
    X(LP_TEXT_LONGEST_TURN, "Longest turn", "Turno más largo")                                                       \
    X(LP_TEXT_LIFE_LOST_GAINED, "Life lost / gained", "Vida perdida / ganada")                                       \
    X(LP_TEXT_LOWEST_LIFE, "Lowest life", "Vida mínima")                                                             \
    X(LP_TEXT_DAMAGE_DEALT_TAKEN, "Commander damage dealt / taken", "Daño de comandante hecho / recibido")           \
    X(LP_TEXT_TIME_AS_MONARCH, "Time as Monarch", "Tiempo como Monarca")                                             \
    X(LP_TEXT_RESULT, "Result", "Resultado")                                                                         \
    X(LP_TEXT_STILL_IN, "Still in", "Sigue en juego")                                                                \
    X(LP_TEXT_ROUND_AT, "Round %u · %s", "Ronda %u · %s")                                                            \
    X(LP_TEXT_MAKE_WINNER, "Make winner", "Hacer ganador")                                                           \
    X(LP_TEXT_KEEP_PLAYING, "Keep playing", "Seguir jugando")                                                        \
    /* History and group life */                                                                                     \
    X(LP_TEXT_HISTORY_DRAINS, "%s drains %d", "%s drena %d")                                                         \
    X(LP_TEXT_HISTORY_DRAIN_DETAIL, "Each opponent −%d · %s %s", "Cada rival −%d · %s %s")                           \
    X(LP_TEXT_HISTORY_EACH_OPPONENT, "%s: each opponent −%d", "%s: cada rival −%d")                                  \
    X(LP_TEXT_PLAYERS_N_ONE, "%u player", "%u jugador")                                                              \
    X(LP_TEXT_PLAYERS_N_MANY, "%u players", "%u jugadores")                                                          \
    X(LP_TEXT_HISTORY_EVERYONE, "Everyone %s", "Todos %s")                                                           \
    X(LP_TEXT_HISTORY_SWAPS, "%s swaps life with %s", "%s intercambia la vida con %s")                               \
    X(LP_TEXT_UNIT_POISON, "poison", "veneno")                                                                       \
    X(LP_TEXT_UNIT_TAX, "tax", "impuesto")                                                                           \
    X(LP_TEXT_UNIT_TURN, "turn", "turno")                                                                            \
    X(LP_TEXT_UNIT_DAMAGE, "damage", "daño")                                                                         \
    X(LP_TEXT_UNIT_LIFE, "life", "vida")                                                                             \
    X(LP_TEXT_UNIT_LIFE_SIGNED_ONE, "%s life", "%s vida")                                                            \
    X(LP_TEXT_UNIT_LIFE_SIGNED_MANY, "%s life", "%s vidas")                                                          \
    X(LP_TEXT_BACK_IN_THE_GAME, "Back in the game", "Vuelve a la partida")                                           \
    X(LP_TEXT_SEAT_TURN, "%s's turn", "Turno de %s")                                                                 \
    X(LP_TEXT_ENDED_THEIR_TURN, "%s ended their turn", "%s acabó su turno")                                          \
    X(LP_TEXT_EXTRA_TURN_AFTER, "Extra turn after this one", "Turno extra después de este")                          \
    X(LP_TEXT_FROM_COMMANDER, "From %s's commander", "Del comandante de %s")                                         \
    X(LP_TEXT_NO_CHANGES_YET, "No changes yet", "Aún no hay cambios")                                                \
    X(LP_TEXT_NOBODY_TO_CHANGE, "Nobody to change", "No hay a quién cambiar")                                        \
    X(LP_TEXT_PREVIEW_DRAIN_ONE, "%s loses %d · %s gains %d", "%s pierde %d · %s gana %d")                           \
    X(LP_TEXT_PREVIEW_DRAIN_MANY, "%s lose %d · %s gains %d", "%s pierden %d · %s gana %d")                          \
    X(LP_TEXT_PREVIEW_GAIN_ONE, "%s gains %d", "%s gana %d")                                                         \
    X(LP_TEXT_PREVIEW_GAIN_MANY, "%s gain %d", "%s ganan %d")                                                        \
    X(LP_TEXT_PREVIEW_LOSE_ONE, "%s loses %d", "%s pierde %d")                                                       \
    X(LP_TEXT_PREVIEW_LOSE_MANY, "%s lose %d", "%s pierden %d")                                                      \
    X(LP_TEXT_EVERY_PLAYER_STILL_IN, "Every player still in", "Todos los que siguen en juego")                       \
    X(LP_TEXT_WHO, "Who", "Quién")                                                                                   \
    X(LP_TEXT_GROUP_TITLE, "Drain and group life", "Drenar y vida en grupo")                                         \
    X(LP_TEXT_GROUP_EACH_OPPONENT, "Each opponent loses", "Cada rival pierde")                                       \
    X(LP_TEXT_GROUP_EVERYONE_LOSES, "Everyone loses", "Todos pierden")                                               \
    X(LP_TEXT_GROUP_EVERYONE_GAINS, "Everyone gains", "Todos ganan")                                                 \
    X(LP_TEXT_AMOUNT, "Amount", "Cantidad")                                                                          \
    /* Leaving the game and the match sheet */                                                                       \
    X(LP_TEXT_TAP_AGAIN_TO_END, "Tap again to end the game", "Toca otra vez para terminar")                          \
    X(LP_TEXT_WON_THE_GAME, "Won the game", "Ganó la partida")                                                       \
    X(LP_TEXT_OPENS_FINAL_SUMMARY, "Opens the final summary.", "Abre el resumen final.")                             \
    X(LP_TEXT_ALTERNATE_WIN, "An alternate win ends the game.", "Una victoria alternativa acaba la partida.")        \
    X(LP_TEXT_CONCEDE, "Concede", "Rendirse")                                                                        \
    X(LP_TEXT_CONCEDE_NOTE, "Out now; life and counters stay.", "Fuera ya; la vida y los contadores se quedan.")     \
    X(LP_TEXT_LOST_NOTE, "Empty library, or a card says so.", "Biblioteca vacía, o lo dice una carta.")              \
    X(LP_TEXT_LEAVES_THE_GAME, "%s leaves the game", "%s abandona la partida")                                       \
    X(LP_TEXT_MATCH_TITLE, "%s · match", "%s · duelo")                                                               \
    X(LP_TEXT_MATCH_HINT, "Games won by %s: tap to fill or clear", "Partidas ganadas por %s: toca para marcar o borrar") \
    X(LP_TEXT_WINS_THE_MATCH, "%s wins the match", "%s gana el duelo")                                               \
    X(LP_TEXT_MATCH_GAME_N, "Best of three · game %u", "Al mejor de tres · partida %u")                              \
    X(LP_TEXT_MATCH_GAME_WON, "Won", "Ganada")                                                                       \
    /* Player sheet */                                                                                               \
    X(LP_TEXT_REMINDER_LOSE_ONE, "Lose %u life", "Pierde %u vida")                                                   \
    X(LP_TEXT_REMINDER_LOSE_MANY, "Lose %u life", "Pierde %u vidas")                                                 \
    X(LP_TEXT_REMINDER_GAIN_ONE, "Gain %u life", "Gana %u vida")                                                     \
    X(LP_TEXT_REMINDER_GAIN_MANY, "Gain %u life", "Gana %u vidas")                                                   \
    X(LP_TEXT_REMINDER_DRAW_MANY, "Draw %u cards", "Roba %u cartas")                                                 \
    X(LP_TEXT_UPKEEP_TRIGGER, "Upkeep trigger", "Disparo de mantenimiento")                                          \
    X(LP_TEXT_END_STEP_TRIGGER, "End step trigger", "Disparo de paso final")                                         \
    X(LP_TEXT_REMINDERS_SET_ONE, "%u set · %s%s", "%u activo · %s%s")                                                \
    X(LP_TEXT_REMINDERS_SET_MANY, "%u set · %s%s", "%u activos · %s%s")                                              \
    X(LP_TEXT_REMINDERS_NOTE, "Upkeep and end-step triggers.", "Disparos en mantenimiento y paso final.")            \
    X(LP_TEXT_EXTRA_ONLY_OWN_TURN, "Only on your own turn.", "Solo en tu propio turno.")                             \
    X(LP_TEXT_EXTRA_QUEUED_MAX, "%u queued, the most at once.", "%u en cola, el máximo.")                            \
    X(LP_TEXT_EXTRA_QUEUED, "%u queued · tap to add another", "%u en cola · toca para otro")                         \
    X(LP_TEXT_EXTRA_NOTE, "Another turn after this one.", "Otro turno después de este.")                             \
    X(LP_TEXT_CHANGE_LIFE, "Change life", "Cambiar vida")                                                            \
    X(LP_TEXT_CHANGE_LIFE_NOTE, "Lose, gain or set an exact amount.", "Pierde, gana o fija una cantidad exacta.")    \
    X(LP_TEXT_SWAP_LIFE, "Swap life", "Intercambiar vida")                                                           \
    X(LP_TEXT_SWAP_LIFE_NOTE, "Exchange totals with another player.", "Intercambia el total con otro jugador.")      \
    X(LP_TEXT_REMINDERS, "Reminders", "Recordatorios")                                                               \
    X(LP_TEXT_LEAVE_GAME_NOTE, "Concede, lost another way, or won.", "Rendirse, perder de otra forma o ganar.")      \
    X(LP_TEXT_LIFE_TOTAL, "Life %d", "Vida %d")                                                                      \
    X(LP_TEXT_LIFE_TOTAL_NEGATIVE, "Life −%d", "Vida −%d")                                                           \
    X(LP_TEXT_LOSE, "Lose", "Perder")                                                                                \
    X(LP_TEXT_FROM_THE_TOTAL, "from the total", "del total")                                                         \
    X(LP_TEXT_GAIN, "Gain", "Ganar")                                                                                 \
    X(LP_TEXT_TO_THE_TOTAL, "to the total", "al total")                                                              \
    X(LP_TEXT_SET_TO, "Set to", "Fijar en")                                                                          \
    X(LP_TEXT_AN_EXACT_TOTAL, "an exact total", "un total exacto")                                                   \
    X(LP_TEXT_LOSE_N, "Lose %d", "Perder %d")                                                                        \
    X(LP_TEXT_GAIN_N, "Gain %d", "Ganar %d")                                                                         \
    X(LP_TEXT_SET_TO_N, "Set to %d", "Fijar en %d")                                                                  \
    X(LP_TEXT_NO_CHANGE, "No change", "Sin cambio")                                                                  \
    X(LP_TEXT_TYPE_AN_AMOUNT, "Type an amount", "Escribe una cantidad")                                              \
    X(LP_TEXT_SHEET_LIFE, "life", "vida")                                                                            \
    X(LP_TEXT_SWAP_HINT, "Tap a player to swap life totals with %s (%d). History \xEF\x81\x94 Undo swaps them back.", \
      "Toca un jugador para intercambiar la vida con %s (%d). Historial \xEF\x81\x94 Deshacer lo revierte.")         \
    X(LP_TEXT_OUT, "Out", "Fuera")                                                                                   \
    X(LP_TEXT_SAME_TOTAL, "Same total", "Mismo total")                                                               \
    X(LP_TEXT_SHEET_SWAP, "swap life", "intercambio")                                                                \
    X(LP_TEXT_CARDS, "Cards", "Cartas")                                                                              \
    X(LP_TEXT_SHOWS_AT_UPKEEP, "Shows %s when %s's turn begins%s.", "Aparece %s al empezar el turno de %s%s.")       \
    X(LP_TEXT_SHOWS_AT_END_STEP, "Shows %s when %s ends the turn%s.", "Aparece %s cuando %s acaba el turno%s.")      \
    X(LP_TEXT_WITH_APPLY, ", with Apply", ", con Aplicar")                                                           \
    X(LP_TEXT_ADD_REMINDER, "Add reminder", "Añadir recordatorio")                                                   \
    X(LP_TEXT_REMINDERS_TITLE, "%s · reminders", "%s · recordatorios")                                               \
    X(LP_TEXT_REMINDERS_INTRO,                                                                                       \
      "For triggers that repeat every turn. Each shows on %s's panel when the turn begins (upkeep) or ends (end step).", \
      "Para disparos de cada turno: aparecen en el panel de %s al empezar su turno (mantenimiento) o al acabarlo (paso final).") \
    X(LP_TEXT_UPKEEP_WHEN, "Upkeep: when the turn begins", "Mantenimiento: al empezar el turno")                     \
    X(LP_TEXT_END_STEP_WHEN, "End step: when the turn ends", "Paso final: al acabar el turno")                       \
    X(LP_TEXT_ADD_REMINDER_BUTTON, "+ Add reminder", "+ Añadir recordatorio")                                        \
    X(LP_TEXT_REMINDERS_FULL, "Up to 3 reminders: remove one to add another.", "Hasta 3 recordatorios: quita uno para añadir otro.") \
    X(LP_TEXT_WHEN, "When", "Cuándo")                                                                                \
    X(LP_TEXT_UPKEEP, "Upkeep", "Mantenimiento")                                                                     \
    X(LP_TEXT_END_STEP, "End step", "Paso final")                                                                    \
    X(LP_TEXT_WHAT, "What", "Qué")                                                                                   \
    X(LP_TEXT_LOSE_LIFE, "Lose life", "Perder vida")                                                                 \
    X(LP_TEXT_GAIN_LIFE, "Gain life", "Ganar vida")                                                                  \
    X(LP_TEXT_DRAW, "Draw", "Robar")                                                                                 \
    X(LP_TEXT_OTHER, "Other", "Otro")                                                                                \
    X(LP_TEXT_SHEET_REMINDERS, "reminders", "recordatorios")                                                         \
    /* Records */                                                                                                    \
    X(LP_TEXT_OUT_BY_LIFE, "Life", "Vida")                                                                           \
    X(LP_TEXT_OUT_BY_POISON, "Poison", "Veneno")                                                                     \
    X(LP_TEXT_OUT_BY_COMMANDER, "Commander", "Comandante")                                                           \
    X(LP_TEXT_OUT_BY_CONCEDED, "Conceded", "Rendición")                                                              \
    X(LP_TEXT_OUT_BY_LOST, "Lost", "Otra forma")                                                                     \
    X(LP_TEXT_MON, "Mon", "lun")                                                                                     \
    X(LP_TEXT_TUE, "Tue", "mar")                                                                                     \
    X(LP_TEXT_WED, "Wed", "mié")                                                                                     \
    X(LP_TEXT_THU, "Thu", "jue")                                                                                     \
    X(LP_TEXT_FRI, "Fri", "vie")                                                                                     \
    X(LP_TEXT_SAT, "Sat", "sáb")                                                                                     \
    X(LP_TEXT_SUN, "Sun", "dom")                                                                                     \
    X(LP_TEXT_JAN, "Jan", "ene")                                                                                     \
    X(LP_TEXT_FEB, "Feb", "feb")                                                                                     \
    X(LP_TEXT_MAR, "Mar", "mar")                                                                                     \
    X(LP_TEXT_APR, "Apr", "abr")                                                                                     \
    X(LP_TEXT_MAY, "May", "may")                                                                                     \
    X(LP_TEXT_JUN, "Jun", "jun")                                                                                     \
    X(LP_TEXT_JUL, "Jul", "jul")                                                                                     \
    X(LP_TEXT_AUG, "Aug", "ago")                                                                                     \
    X(LP_TEXT_SEP, "Sep", "sep")                                                                                     \
    X(LP_TEXT_OCT, "Oct", "oct")                                                                                     \
    X(LP_TEXT_NOV, "Nov", "nov")                                                                                     \
    X(LP_TEXT_DEC, "Dec", "dic")                                                                                     \
    X(LP_TEXT_NO_RECORDS_YET,                                                                                        \
      "No records yet. A game counts here when it ends with a winner, for each player with a saved name (Settings, Players, Name).", \
      "Aún no hay récords. Una partida cuenta aquí cuando acaba con un ganador, para cada jugador con nombre guardado (Ajustes, Jugadores, Nombre).") \
    X(LP_TEXT_GAMES_N_ONE, "%lu game", "%lu partida")                                                                \
    X(LP_TEXT_GAMES_N_MANY, "%lu games", "%lu partidas")                                                             \
    X(LP_TEXT_MATCHES_N_ONE, "%lu match", "%lu duelo")                                                               \
    X(LP_TEXT_MATCHES_N_MANY, "%lu matches", "%lu duelos")                                                           \
    X(LP_TEXT_FIRST_WON_AVERAGE, "First player won %u %% · average game %s", "Gana quien empieza %u %% · partida media %s") \
    X(LP_TEXT_MATCHES_ONLY, "Best-of-three matches only", "Solo duelos al mejor de tres")                            \
    X(LP_TEXT_CARD_WON, "%lu of %lu won", "%lu/%lu ganadas")                                                         \
    X(LP_TEXT_NONE, "None", "Ninguna")                                                                               \
    X(LP_TEXT_WINS_N_ONE, "%d win", "%d victoria")                                                                   \
    X(LP_TEXT_WINS_N_MANY, "%d wins", "%d victorias")                                                                \
    X(LP_TEXT_LOSSES_N_ONE, "%d loss", "%d derrota")                                                                 \
    X(LP_TEXT_LOSSES_N_MANY, "%d losses", "%d derrotas")                                                             \
    X(LP_TEXT_KIND_WON, "%u of %u won", "%u de %u ganadas")                                                          \
    X(LP_TEXT_KIND_MATCHES_WON, "%u of %u matches won", "%u de %u duelos ganados")                                   \
    X(LP_TEXT_LONGEST_GAME, "Longest game", "Partida más larga")                                                     \
    X(LP_TEXT_OUT_BY, "Out by", "Eliminado por")                                                                     \
    X(LP_TEXT_NOBODY, "Nobody", "Nadie")                                                                             \
    X(LP_TEXT_BEATEN_MOST_BY, "Beaten most by", "Le gana más")                                                       \
    X(LP_TEXT_STREAK, "Streak", "Racha")                                                                             \
    X(LP_TEXT_RESET_RECORDS, "Reset records", "Borrar récords")                                                      \
    X(LP_TEXT_FIRST_WON_SHARE, "%u of %u (%u %%)", "%u de %u (%u %%)")                                               \
    X(LP_TEXT_FIRST_PLAYER_WON, "First player won", "Gana quien empieza")                                            \
    X(LP_TEXT_GAME_N, "Game %lu · %s", "Partida %lu · %s")                                                           \
    X(LP_TEXT_WON_BY, "Won by", "Ganada por")                                                                        \
    X(LP_TEXT_PLAYED, "Played", "Jugadas")                                                                           \
    X(LP_TEXT_WON, "Won", "Ganadas")                                                                                 \
    X(LP_TEXT_WIN_RATE, "Win rate", "Victorias")                                                                     \
    X(LP_TEXT_GAMES, "Games", "Partidas")                                                                            \
    X(LP_TEXT_AVERAGE, "Average", "Media")                                                                           \
    X(LP_TEXT_LONGEST, "Longest", "Más larga")                                                                       \
    X(LP_TEXT_GROUP, "Group", "Grupo")                                                                               \
    X(LP_TEXT_DELETE_LAST_GAME, "Delete last game", "Borrar última partida")                                         \
    /* Settings */                                                                                                   \
    X(LP_TEXT_SEAT_TAB, "P%u", "J%u")                                                                                \
    X(LP_TEXT_NAME, "Name", "Nombre")                                                                                \
    X(LP_TEXT_COLOR, "Color", "Color")                                                                               \
    X(LP_TEXT_ADD_NAME_SLOT, "+ Add name", "+ Añadir nombre")                                                        \
    X(LP_TEXT_SAVED_NAMES, "Saved names", "Nombres guardados")                                                       \
    X(LP_TEXT_KEY_CLEAR, "Clear", "Borrar")                                                                          \
    X(LP_TEXT_KEY_SPACE, "space", "espacio")                                                                         \
    X(LP_TEXT_KEY_SAVE, "Save", "Guardar")                                                                           \
    X(LP_TEXT_LETTERS_LEFT_ONE, "%d letter left", "Queda %d letra")                                                  \
    X(LP_TEXT_LETTERS_LEFT_MANY, "%d letters left", "Quedan %d letras")                                              \
    X(LP_TEXT_ADD_NAME, "Add name", "Añadir nombre")                                                                 \
    X(LP_TEXT_EDIT_NAME, "Edit name", "Editar nombre")                                                               \
    X(LP_TEXT_HOLD_STEP_CAPTION, "Hold a half to change life by", "Al mantener una mitad, la vida cambia de")        \
    X(LP_TEXT_TURN_COUNTER, "Turn counter on the hub", "Contador de turnos en el centro")                            \
    X(LP_TEXT_TURN_COUNTER_SUB, "Off: the hub shows a menu icon", "Apagado: el centro muestra un icono de menú")     \
    X(LP_TEXT_TURN_TIMER, "Turn timer", "Reloj de turno")                                                            \
    X(LP_TEXT_TURN_TIMER_SUB, "Clock under the turn, restarts each turn", "Reloj bajo el turno, empieza de cero cada turno") \
    X(LP_TEXT_CROWN, "Crown", "Corona")                                                                              \
    X(LP_TEXT_CROWN_CHIP, "Chip", "Chip")                                                                            \
    X(LP_TEXT_CROWN_NAME, "Name", "Nombre")                                                                          \
    X(LP_TEXT_CROWN_CORNER, "Corner", "Esquina")                                                                     \
    X(LP_TEXT_SOUND, "Sound", "Sonido")                                                                              \
    X(LP_TEXT_SOUND_OFF, "Off", "No")                                                                                \
    X(LP_TEXT_SOUND_ALERTS, "Alerts", "Avisos")                                                                      \
    X(LP_TEXT_SOUND_ALL, "All", "Todo")                                                                              \
    X(LP_TEXT_MICROSD_CARD, "microSD card", "Tarjeta microSD")                                                       \
    X(LP_TEXT_CARD_SUB_SAME, "Up to date", "Al día")                                                                 \
    X(LP_TEXT_CARD_SUB_DIFFERS, "Differs", "Distinta")                                                               \
    X(LP_TEXT_CARD_SUB_NO_COPY, "No copy yet", "Sin copia")                                                          \
    X(LP_TEXT_CARD_SUB_NO_CARD, "No card", "Sin tarjeta")                                                            \
    X(LP_TEXT_CARD_SUB_UNREADABLE, "Unreadable", "Ilegible")                                                         \
    X(LP_TEXT_CARD, "Card", "Tarjeta")                                                                               \
    X(LP_TEXT_CARD_READY, "Ready", "Lista")                                                                          \
    X(LP_TEXT_CARD_NOT_FOUND, "Not found", "No encontrada")                                                          \
    X(LP_TEXT_CARD_COPY, "Settings copy", "Copia de ajustes")                                                        \
    X(LP_TEXT_CARD_COPY_SAME, "Up to date", "Al día")                                                                \
    X(LP_TEXT_CARD_COPY_DIFFERS, "Differs from this pad", "Distinta de este pad")                                    \
    X(LP_TEXT_CARD_COPY_NONE, "Not saved yet", "Aún no guardada")                                                    \
    X(LP_TEXT_CARD_COPY_UNREADABLE, "Can't be read", "No se puede leer")                                             \
    X(LP_TEXT_CARD_NAMES, "Names on the card", "Nombres en la tarjeta")                                              \
    X(LP_TEXT_CARD_NOTE,                                                                                             \
      "Every finished game adds a line to the archive. The settings and saved names are copied after each change.", \
      "Cada partida terminada añade una línea al archivo. Los ajustes y los nombres se copian tras cada cambio.") \
    X(LP_TEXT_CARD_NOTE_DIFFERS,                                                                                     \
      "Restore replaces every setting and saved name on this pad with the card's copy.", \
      "Restaurar cambia todos los ajustes y nombres guardados de este pad por los de la copia.") \
    X(LP_TEXT_CARD_NOTE_NO_CARD,                                                                                     \
      "Insert a FAT16 or FAT32 card and restart the board: it looks for one only when it starts. Without a card, games are not archived and the settings are not copied.", \
      "Mete una tarjeta FAT16 o FAT32 y reinicia: solo la busca al arrancar. Sin tarjeta, ni se archivan las partidas ni se copian los ajustes.") \
    X(LP_TEXT_MICROSD_TILE, "microSD", "microSD")                                                                    \
    X(LP_TEXT_WIFI, "Wi-Fi", "Wi-Fi")                                                                                \
    X(LP_TEXT_WIFI_SUB_OFF, "Turned off", "Apagado")                                                                 \
    X(LP_TEXT_WIFI_SUB_NONE, "Not available", "No disponible")                                                       \
    X(LP_TEXT_WIFI_TEXT,                                                                                             \
      "Use your phone to edit names and settings, read the records, download the game archive and check the system.", \
      "Desde el móvil puedes editar los nombres y los ajustes, ver los récords, descargar el archivo de partidas y consultar el estado del sistema.") \
    X(LP_TEXT_WIFI_NOTE,                                                                                             \
      "Lifepad makes its own network: nothing goes to the internet. It stays on only while this screen is open.", \
      "Lifepad crea su propia red: nada sale a internet. Solo está encendida mientras esta pantalla esté abierta.") \
    X(LP_TEXT_WIFI_NOTE_NONE, "This build has no Wi-Fi.", "Esta versión no tiene Wi-Fi.")                            \
    X(LP_TEXT_WIFI_TIMEOUT, "Turned off after 10 minutes without use.", "Se ha apagado tras 10 minutos sin uso.")    \
    X(LP_TEXT_WIFI_FAILED, "Wi-Fi could not start.", "No se ha podido encender el Wi-Fi.")                           \
    X(LP_TEXT_WIFI_TURN_ON, "Turn on Wi-Fi", "Encender el Wi-Fi")                                                    \
    X(LP_TEXT_WIFI_STARTING, "Turning on...", "Encendiendo...")                                                      \
    X(LP_TEXT_WIFI_TRY_AGAIN, "Try again", "Reintentar")                                                             \
    X(LP_TEXT_WIFI_JOIN, "· Join", "· Conéctate")                                                                    \
    X(LP_TEXT_WIFI_OPEN, "· Open", "· Abre")                                                                         \
    X(LP_TEXT_WIFI_PASSWORD, "Password", "Contraseña")                                                               \
    X(LP_TEXT_WIFI_PASSWORD_SAME, "Password · fixed", "Contraseña · fija")                                           \
    X(LP_TEXT_WIFI_SAME, "Same password every time", "Misma contraseña siempre")                                     \
    X(LP_TEXT_WIFI_SAME_SUB, "What joined once reconnects by itself", "Lo que se conectó una vez se reconecta solo") \
    X(LP_TEXT_WIFI_OFF_NOTE,                                                                                         \
      "Turns off when you leave or after 10 min idle.", \
      "Se apaga al salir o tras 10 min sin uso.") \
    X(LP_TEXT_WIFI_TURN_OFF, "Turn off", "Apagar")                                                                   \
    X(LP_TEXT_WIFI_NO_PHONES, "No phones yet", "Ningún móvil aún")                                                   \
    X(LP_TEXT_WIFI_PHONE_ONE, "%u phone", "%u móvil")                                                                \
    X(LP_TEXT_WIFI_PHONE_MANY, "%u phones", "%u móviles")                                                            \
    X(LP_TEXT_REMOTE, "Remote", "Mando")                                                                             \
    X(LP_TEXT_REMOTE_SUB_NONE, "Not paired", "Ninguno")                                                              \
    X(LP_TEXT_REMOTE_SUB_CONNECTED, "Connected", "Conectado")                                                        \
    X(LP_TEXT_REMOTE_SUB_ASLEEP, "Asleep", "Dormido")                                                                \
    X(LP_TEXT_REMOTE_SUB_PAUSED, "Paused", "En pausa")                                                               \
    X(LP_TEXT_REMOTE_SUB_UNAVAILABLE, "Not available", "No disponible")                                              \
    X(LP_TEXT_REMOTE_TEXT,                                                                                           \
      "End the turn from anywhere at the table with a Bluetooth button: a camera shutter remote, a page turner or any one-key keyboard.", \
      "Pasa el turno desde cualquier sitio con un botón Bluetooth: un disparador de cámara, un pasapáginas o un teclado de una tecla.") \
    X(LP_TEXT_REMOTE_NOTE,                                                                                           \
      "A press does what tapping the gold name pill does, when the table shows with nothing open over it. Bluetooth stays off until a remote is paired.", \
      "Una pulsación hace lo mismo que tocar el nombre dorado, si se ve la mesa sin nada abierto encima. El Bluetooth sigue apagado hasta emparejar un mando.") \
    X(LP_TEXT_REMOTE_NOTE_NONE, "This build has no Bluetooth.", "Esta versión no tiene Bluetooth.")                  \
    X(LP_TEXT_REMOTE_FAILED,                                                                                         \
      "%s did not pair. Press its button and try again.", \
      "%s no se ha emparejado. Púlsalo y reinténtalo.") \
    X(LP_TEXT_REMOTE_PAIR, "Pair a remote", "Emparejar un mando")                                                    \
    X(LP_TEXT_REMOTE_TRY_AGAIN, "Try again", "Reintentar")                                                           \
    X(LP_TEXT_REMOTE_WAKE,                                                                                           \
      "Press a button on the remote to wake it, then tap it below.", \
      "Pulsa el mando para despertarlo y tócalo abajo.") \
    X(LP_TEXT_REMOTE_SEARCHING, "Searching...", "Buscando...")                                                       \
    X(LP_TEXT_REMOTE_NEARBY_SEARCHING, "Nearby · searching...", "Cerca · buscando...")                               \
    X(LP_TEXT_REMOTE_NEARBY, "Nearby", "Cerca")                                                                      \
    X(LP_TEXT_REMOTE_PAIRING, "Pairing...", "Emparejando...")                                                        \
    X(LP_TEXT_REMOTE_STATE, "State", "Estado")                                                                       \
    X(LP_TEXT_REMOTE_ASLEEP_LONG, "Asleep · a press wakes it", "Dormido · una pulsación lo despierta")               \
    X(LP_TEXT_REMOTE_PAUSED_LONG, "Off while Wi-Fi is on", "Apagado mientras hay Wi-Fi")                             \
    X(LP_TEXT_REMOTE_TEST, "Press the remote to test it", "Pulsa el mando para probarlo")                            \
    X(LP_TEXT_REMOTE_TEST_SUB, "This screen only shows the press", "Aquí solo se muestra la pulsación")              \
    X(LP_TEXT_REMOTE_RECEIVED, "Press received", "Pulsación recibida")                                               \
    X(LP_TEXT_REMOTE_TABLE_NOTE,                                                                                     \
      "On the table, a press ends the active player's turn. Remotes sleep after a while without use; the press that wakes one still counts.", \
      "En la mesa, una pulsación pasa el turno del jugador activo. Los mandos se duermen si no se usan; la pulsación que despierta uno también cuenta.") \
    X(LP_TEXT_REMOTE_FORGET, "Forget remote", "Olvidar mando")                                                       \
    X(LP_TEXT_REMOTE_PAIR_ANOTHER, "Pair another", "Emparejar otro")                                                 \
    X(LP_TEXT_UPDATE_TITLE, "Updating to %s", "Actualizando a la %s")                                                \
    X(LP_TEXT_UPDATE_RESTARTING, "Restarting into %s", "Reiniciando con la %s")                                      \
    X(LP_TEXT_UPDATE_SENDING, "A phone is sending the new firmware.", "Un móvil está enviando el firmware nuevo.")   \
    X(LP_TEXT_UPDATE_DONE, "Done. Lifepad restarts in a moment.", "Listo. Lifepad se reinicia enseguida.")           \
    X(LP_TEXT_UPDATE_PERCENT, "%u %%", "%u %%")                                                                      \
    X(LP_TEXT_UPDATE_NOTE,                                                                                           \
      "Keep Lifepad plugged in. It restarts by itself when the update is done; the game in progress is kept.",      \
      "No desconectes Lifepad. Se reinicia solo al terminar y la partida en curso se conserva.")                    \
    X(LP_TEXT_UPDATE_NOT_LIFEPAD, "The file is not a Lifepad firmware. Lifepad still runs %s.",                      \
      "El archivo no es un firmware de Lifepad. Lifepad sigue con la %s.")                                          \
    X(LP_TEXT_UPDATE_BAD_IMAGE, "The file is damaged. Lifepad still runs %s.",                                       \
      "El archivo está dañado. Lifepad sigue con la %s.")                                                           \
    X(LP_TEXT_UPDATE_TOO_BIG, "The file is too big. Lifepad still runs %s.",                                         \
      "El archivo es demasiado grande. Lifepad sigue con la %s.")                                                   \
    X(LP_TEXT_UPDATE_TOO_OLD, "The file is a version from before updates over Wi-Fi. Lifepad still runs %s.",       \
      "El archivo es una versión anterior a las actualizaciones por Wi-Fi. Lifepad sigue con la %s.")              \
    X(LP_TEXT_UPDATE_LOST,"The phone stopped sending the update. Lifepad still runs %s.",                           \
      "El móvil dejó de enviar la actualización. Lifepad sigue con la %s.")                                         \
    X(LP_TEXT_UPDATE_FLASH, "The memory could not be written. Lifepad still runs %s.",                               \
      "No se ha podido escribir en la memoria. Lifepad sigue con la %s.")                                           \
    X(LP_TEXT_RESTORE_SETTINGS, "Restore settings", "Restaurar ajustes")                                             \
    X(LP_TEXT_CARD_OFFER_TITLE, "Settings on the card", "Ajustes en la tarjeta")                                     \
    X(LP_TEXT_CARD_OFFER,                                                                                            \
      "This pad started with its default settings. The microSD card has a copy of the settings and saved names (%s). Restore it?", \
      "Este pad ha arrancado con los ajustes por defecto. La tarjeta tiene una copia de los ajustes y los nombres (%s). ¿Restaurarla?") \
    X(LP_TEXT_KEEP_DEFAULTS, "Keep defaults", "Mantener")                                                            \
    X(LP_TEXT_RESTORE, "Restore", "Restaurar")                                                                       \
    X(LP_TEXT_BRIGHTNESS, "Brightness", "Brillo")                                                                    \
    X(LP_TEXT_SLEEP_AFTER, "Sleep after", "Apagar tras")                                                             \
    X(LP_TEXT_DIM_WHEN_IDLE, "Dim when idle", "Atenuar en reposo")                                                   \
    X(LP_TEXT_DIM_WHEN_IDLE_SUB, "After 1 min without touches", "Tras 1 min sin tocar")                              \
    X(LP_TEXT_STAY_AWAKE, "Stay awake during a game", "No apagar durante la partida")                                \
    X(LP_TEXT_LANGUAGE, "Language", "Idioma")                                                                        \
    X(LP_TEXT_LANGUAGE_ENGLISH, "English", "English")                                                                \
    X(LP_TEXT_LANGUAGE_SPANISH, "Español", "Español")                                                                \
    X(LP_TEXT_POISON_COUNTERS, "Poison counters", "Contadores de veneno")                                            \
    X(LP_TEXT_OFF_BY_DEFAULT, "Off by default", "Desactivado de serie")                                              \
    X(LP_TEXT_COMMANDER_DAMAGE, "Commander damage", "Daño de comandante")                                            \
    X(LP_TEXT_COMMANDER_GAMES_ONLY, "Commander games only", "Solo en Commander")                                     \
    X(LP_TEXT_DAMAGE_LOWERS_LIFE, "Commander damage lowers life", "El daño de comandante resta vida")                \
    X(LP_TEXT_MONARCH_SUB, "Reminds the Monarch to draw a card", "Recuerda al Monarca que robe una carta")           \
    X(LP_TEXT_COMMANDER_TAX, "Commander tax", "Impuesto de comandante")                                              \
    X(LP_TEXT_VERSION, "Version %s", "Versión %s")                                                                   \
    X(LP_TEXT_VERSION_BUILT, "Version %s · %s", "Versión %s · %s")                                                   \
    /* For lp_update_build_date: twelve names separated by single spaces. */                                         \
    X(LP_TEXT_MONTHS, "Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec", "ene feb mar abr may jun jul ago sep oct nov dic") \
    X(LP_TEXT_ABOUT_TEXT, "A life counter for tabletop card games on the Waveshare ESP32-S3-Touch-LCD-4.",           \
      "Un contador de vidas para juegos de cartas en la Waveshare ESP32-S3-Touch-LCD-4.")                            \
    X(LP_TEXT_MADE_BY, "Made by Enol Iglesias. MIT License.", "Hecho por Enol Iglesias. Licencia MIT.")              \
    X(LP_TEXT_BUILT_WITH,                                                                                            \
      "Built with LVGL (MIT), the Montserrat font and the Mana font's symbols by Andrew Gioia (both SIL Open Font License 1.1).", \
      "Hecho con LVGL (MIT), la fuente Montserrat y los símbolos de la fuente Mana de Andrew Gioia (ambas con SIL Open Font License 1.1).") \
    /* Wizards of the Coast's Fan Content notice, word for word in every language. */                                \
    X(LP_TEXT_FAN_CONTENT,                                                                                           \
      "Unofficial Fan Content permitted under the Fan Content Policy. Not approved/endorsed by Wizards. Portions of the materials used are property of Wizards of the Coast. (c) Wizards of the Coast LLC.", \
      "Unofficial Fan Content permitted under the Fan Content Policy. Not approved/endorsed by Wizards. Portions of the materials used are property of Wizards of the Coast. (c) Wizards of the Coast LLC.") \
    X(LP_TEXT_COLOR_BLUE, "blue", "azul")                                                                            \
    X(LP_TEXT_COLOR_RED, "red", "rojo")                                                                              \
    X(LP_TEXT_COLOR_GREEN, "green", "verde")                                                                         \
    X(LP_TEXT_COLOR_VIOLET, "violet", "violeta")                                                                     \
    X(LP_TEXT_COLOR_AMBER, "amber", "ámbar")                                                                         \
    X(LP_TEXT_COLOR_TEAL, "teal", "turquesa")                                                                        \
    X(LP_TEXT_COLOR_PINK, "pink", "rosa")                                                                            \
    X(LP_TEXT_COLOR_SLATE, "slate", "pizarra")                                                                       \
    /* Dice and coin */                                                                                              \
    X(LP_TEXT_DICE_TOTAL, "Total %u", "Total %u")                                                                    \
    X(LP_TEXT_DICE_N_ONE, "%u die", "%u dado")                                                                       \
    X(LP_TEXT_DICE_N_MANY, "%u dice", "%u dados")                                                                    \
    X(LP_TEXT_ROLL, "Roll", "Tirar")                                                                                 \
    X(LP_TEXT_HEADS, "HEADS", "CARA")                                                                                \
    X(LP_TEXT_TAILS, "TAILS", "CRUZ")                                                                                \
    X(LP_TEXT_HEADS_SHORT, "H", "C")                                                                                 \
    X(LP_TEXT_TAILS_SHORT, "T", "X")                                                                                 \
    X(LP_TEXT_TAP_TO_FLIP, "TAP TO FLIP", "TOCA PARA LANZAR")                                                        \
    X(LP_TEXT_POWER_HOLD, "Hold to switch off", "Mantén para apagar")                                                \
    X(LP_TEXT_POWER_HOLD_SUB, "Let go to keep playing.", "Suelta para seguir jugando.")                              \
    X(LP_TEXT_POWER_OFF, "Switching off", "Apagando")                                                                \
    X(LP_TEXT_POWER_OFF_SUB, "The game is saved. Press the key to switch on.",                                       \
      "La partida está guardada. Pulsa la tecla para encender.")                                                     \
    X(LP_TEXT_BATTERY_EMPTY, "Battery empty", "Batería agotada")                                                     \
    X(LP_TEXT_BATTERY_EMPTY_SUB,                                                                                     \
      "Switching off in %u s to keep the game. Connect it to a computer to keep playing.",                           \
      "Se apaga en %u s para guardar la partida. Conéctalo a un ordenador para seguir jugando.")                     \
    X(LP_TEXT_BATTERY, "Battery", "Batería")                                                                         \
    X(LP_TEXT_BATTERY_SUB_OFF, "Not fitted", "No puesta")                                                            \
    X(LP_TEXT_BATTERY_NO_READING, "No reading", "Sin lectura")                                                       \
    X(LP_TEXT_BATTERY_FITTED, "Battery fitted", "Batería puesta")                                                    \
    X(LP_TEXT_BATTERY_FITTED_SUB, "The pad cannot tell by itself", "El pad no puede detectarla")                         \
    X(LP_TEXT_BATTERY_LEVEL, "Level", "Nivel")                                                                       \
    X(LP_TEXT_BATTERY_VOLTAGE, "Voltage", "Tensión")                                                                 \
    X(LP_TEXT_BATTERY_CHARGING, "Charging", "Cargando")                                                              \
    X(LP_TEXT_BATTERY_FROM_COMPUTER, "From a computer", "Desde un ordenador")                                        \
    X(LP_TEXT_BATTERY_NOT_CHARGING, "No", "No")                                                                      \
    X(LP_TEXT_BATTERY_NOT_MEASURED, "Not measured on USB", "No se mide con USB")                                     \
    X(LP_TEXT_BATTERY_PERCENT, "%u %%", "%u %%")                                                                     \
    X(LP_TEXT_BATTERY_VOLTS, "%u.%02u V", "%u,%02u V")                                                               \
    X(LP_TEXT_BATTERY_NOTE_OFF,                                                                                      \
      "Turn this on when a battery is plugged into the board: the pad cannot tell by itself while USB is plugged in. Then the level shows on the menus, a low battery warns you, and the pad switches itself off when the battery runs out or after 30 minutes asleep.", \
      "Actívalo cuando pongas una batería en la placa: con el USB enchufado, el pad no puede detectarla. Con el ajuste activado, el nivel sale en los menús, el pad avisa cuando queda poca batería y se apaga solo cuando se agota o tras 30 minutos con la pantalla apagada.") \
    X(LP_TEXT_BATTERY_NOTE_ON,                                                                                       \
      "Unplugging the USB cable switches the pad off: press the power key to start it on the battery. A phone charger charges it too, but the pad only sees a computer.", \
      "Si desenchufas el USB, el pad se apaga: enciéndelo con la tecla. Un cargador de móvil también carga la batería, pero el pad solo detecta un ordenador.")

typedef enum {
#define LP_TEXT_ID(id, english, spanish) id,
    LP_TEXT_LIST(LP_TEXT_ID)
#undef LP_TEXT_ID
    LP_TEXT_COUNT
} lp_text_t;

/* The text `id` in `language`, or "" for an invalid language or id. Never NULL. The pointer stays valid for the
 * whole run, so a label may keep it instead of a copy. */
const char *lp_text(lp_language_t language, lp_text_t id);

/* Whether `text` is the very pointer of one of the table's texts, in any language; then writes its id to `id`.
 * Compares pointers, not contents: a copy is not found. False (and `id` untouched) for NULL arguments. */
bool lp_text_find(const char *text, lp_text_t *id);

#endif
