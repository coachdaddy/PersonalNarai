/* ************************************************************************
*  file: mobact.c , Mobile action module.                 Part of DIKUMUD *
*  Usage: Procedures generating 'intelligent' behavior in the mobiles.    *
*  Copyright (C) 1990, 1991 - see 'license.doc' for complete information. *
************************************************************************* */

#include "structs.h"
#include "db.h"
#include "spells.h"
#include "utils.h"



int check_stat(struct char_data *ch)
{
	int ratio, success;
	char buf[80];

	/* check hit */
	if (GET_LEVEL(ch) > 25) {
		ratio = (100 * GET_HIT(ch)) / hit_limit(ch);
		if (ratio < 50) {
			success = GET_WIS(ch) + GET_INT(ch) + GET_LEVEL(ch);
			if (number(1, 100) < success) {		/* heal */
				switch (GET_CLASS(ch)) {
				case CLASS_CLERIC:
					snprintf(buf, sizeof(buf), " 'full heal' %s",
						GET_NAME(ch));
					break;
				case CLASS_MAGIC_USER:
				case CLASS_WARRIOR:
				case CLASS_THIEF:
					snprintf(buf, sizeof(buf), " 'self heal' %s",
						GET_NAME(ch));
					break;
				}

				do_cast(ch, buf, 0);
				return 1;
			}
			/* 아래 행동들도 몹을 죽게 할 수 있어(반사 피해 등) 매번 확인한다, 2026-11-24 */
		}
	}

	return 0;
}

void mobile_activity2(void)
{
	register struct char_data *ch;
	for (ch = character_list; ch; ch = ch->next) {
		if (ch->in_room == NOWHERE)	/* 이번 펄스에 사라진 몹, 2026-11-24 */
			continue;
		if (IS_NPC(ch) && GET_CLASS(ch) > 30) {
			if (check_stat(ch))
				continue;

			/* fighting */
			if (GET_POS(ch) != POSITION_FIGHTING)
				continue;
			switch (GET_CLASS(ch)) {
			case CLASS_MAGIC_USER:
				magic_user(ch, 0, "");
				break;
			case CLASS_CLERIC:
				cleric(ch, 0, "");
				break;
			case CLASS_THIEF:
				thief(ch, 0, "");
				break;
			case CLASS_WARRIOR:
				warrior(ch, 0, "");
				break;
			}
		}
	}
}

void mobile_activity(void)
{
	register struct char_data *ch;
	struct char_data *tmp_ch = NULL, *cho_ch = NULL;
	struct obj_data *obj, *best_obj;
	int door, found, max;
	int dest_room; // [추가] 목적지 방 번호 저장용
	char buf[100];

	/* son_ogong mirror */
	ch = character_list;
	while (ch) {
		tmp_ch = ch->next;
		if (mob_index[ch->nr].virtual == SON_OGONG_MIRROR) {
			(ch->quest.solved)++;
			if (ch->quest.solved > 50) {
				extract_char(ch, TRUE);
			}
		}
		ch = tmp_ch;
	}

	/*
	 * 루프 중에 몹이 죽거나 사라지면(특수 함수의 extract_char, 선공 중 반사 피해 등)
	 * in_room이 NOWHERE가 된다. 메모리 해제는 펄스 끝으로 미뤄지므로 포인터는 유효하지만,
	 * world[NOWHERE]를 쓰지 않도록 단계마다 확인하고 다음 몹으로 넘어간다, 2026-11-24
	 */
	for (ch = character_list; ch; ch = ch->next) {
		if (ch->in_room == NOWHERE)
			continue;
		if (IS_MOB(ch)) {
			/* Examine call for special procedure */
			if (IS_SET(ch->specials.act, ACT_SPEC) && !no_specials) {
				if (!mob_index[ch->nr].func) {
					snprintf(buf, sizeof(buf),
						"Attempting to call a non-existing MOB func.\n (mobact.c) %s", ch->player.short_descr);
					mudlog(buf);
					REMOVE_BIT(ch->specials.act, ACT_SPEC);
				} else {
					/* DEBUG_LOG("mob_activity exec spec_proc. Name[%s] Vnum[%d] Ptr[%p]", 
                            (ch->player.name ? ch->player.name : "NULL"), mob_index[ch->nr].virtual, ch->player.name); */
                    
					if ((*mob_index[ch->nr].func) (ch, 0, ""))
						/*continue; */ ;
					if (ch->in_room == NOWHERE)	/* 특수 함수가 몹을 없앴음 */
						continue;
				}
			}
			if (AWAKE(ch) && !(ch->specials.fighting)) {
				if (IS_SET(ch->specials.act, ACT_SCAVENGER)) {
					if (world[ch->in_room].contents &&
					    !number(0, 10)) {
						for (max = 1, best_obj = 0,
						     obj = world[ch->in_room].contents;
						     obj; obj = obj->next_content) {
							if (CAN_GET_OBJ(ch, obj)) {
								if (obj->obj_flags.cost > max) {
									best_obj = obj;
									max = obj->obj_flags.cost;
								}
							}
						}	/* for */

						if (best_obj) {
							obj_from_room(best_obj);
							obj_to_char(best_obj, ch);
							act("$n gets $p.", FALSE, ch, best_obj, 0, TO_ROOM);
						}
					}
				}	/* Scavenger */
				if (!IS_SET(ch->specials.act, ACT_SENTINEL) && (GET_POS(ch) == POSITION_STANDING) &&
				    	((door = number(0, 45)) <= 5) && CAN_GO(ch, door)) {
					// 목적지 방 번호를 먼저 가져와 방 번호가 유효한지 확인
                    dest_room = EXIT(ch, door)->to_room;
					if (dest_room != NOWHERE && dest_room >= 0 && dest_room <= top_of_world && 
                        	!IS_SET(world[dest_room].room_flags, NO_MOB)) {
						if (ch->specials.last_direction == door) {
							ch->specials.last_direction = -1;
						} else {
							if (!IS_SET(ch->specials.act, ACT_STAY_ZONE)) {
								ch->specials.last_direction = door;
								do_move(ch, "", ++door);
							} else {
								if (world[dest_room].zone == world[ch->in_room].zone) {
									ch->specials.last_direction = door;
									do_move(ch, "", ++door);
								}
							}
						}
					}
                }
				/* if can go */
				if (ch->in_room == NOWHERE)	/* 이동 중 사라짐(데스트랩 등) */
					continue;
				if (IS_SET(ch->specials.act, ACT_AGGRESSIVE)) {
					found = FALSE;
					for (tmp_ch = world[ch->in_room].people; tmp_ch; tmp_ch = tmp_ch->next_in_room) {
						if (!IS_NPC(tmp_ch) && CAN_SEE(ch, tmp_ch)
						    && (GET_LEVEL(tmp_ch) < IMO)) {
							if
							    (!IS_SET(ch->specials.act,
							    ACT_WIMPY) ||
							    !AWAKE(tmp_ch)) {
								if (!found) {
									cho_ch = tmp_ch;
									found = TRUE;
									if (IS_EVIL(ch) && IS_GOOD(cho_ch) &&
									    IS_AFFECTED(cho_ch, AFF_PROTECT_EVIL)) {
										if (!saves_spell(ch, SAVING_PARA) && 
												GET_LEVEL(ch) < GET_LEVEL (cho_ch)) {
											act("$n tries to attack, but failed miserably.",
											     TRUE, ch, 0, 0, TO_ROOM);
											found = FALSE;
										}
									}
								} else {
									if (number(1, 6) <= 3)
										cho_ch = tmp_ch;
								}	/* else */
							}	/* if IS_SET */
						}	/* if IS_NPC */
					}	/* for */

					if (ch && cho_ch) {
						if (!IS_AFFECTED(cho_ch, AFF_HOLY_SHIELD)) {
							if (found) {
								first_attack(ch, cho_ch);
							}
						} else { }
					}
				}	/* is aggressive */
			}
			/* If AWAKE(ch)   */
			if (ch->in_room == NOWHERE)	/* 선공 중 반사 피해 등으로 죽음 */
				continue;
			if (check_stat(ch))
				continue;
			if (ch->in_room == NOWHERE)
				continue;

			switch (GET_CLASS(ch)) {
			case CLASS_MAGIC_USER:
				magic_user(ch, 0, "");
				break;
			case CLASS_CLERIC:
				cleric(ch, 0, "");
				break;
			case CLASS_THIEF:
				thief(ch, 0, "");
				break;
			case CLASS_WARRIOR:
				warrior(ch, 0, "");
				break;
			}

			/* 아래 행동들도 몹을 죽게 할 수 있어(반사 피해 등) 매번 사라졌는지 확인한다, 2026-11-24 */
			if (ch->in_room != NOWHERE && IS_SET(ch->specials.act, ACT_DRAGON)) {
				dragon(ch, 0, "");
			}
			if (ch->in_room != NOWHERE && IS_SET(ch->specials.act, ACT_SHOOTER)) {
				shooter(ch, 0, "");
			}
			if (ch->in_room != NOWHERE && IS_SET(ch->specials.act, ACT_FIGHTER)) {
				kickbasher(ch, 0, "");
			}
			if (ch->in_room != NOWHERE && IS_SET(ch->specials.act, ACT_SPITTER)) {
				spitter(ch, 0, "");
			}
			if (ch->in_room != NOWHERE && IS_SET(ch->specials.act, ACT_PALADIN)) {
				paladin(ch, 0, "");
			}
			if (ch->in_room != NOWHERE && IS_SET(ch->specials.act, ACT_GUARD)) {
				cityguard(ch, 0, "");
			}
			if (ch->in_room != NOWHERE && IS_SET(ch->specials.act, ACT_SUPERGUARD)) {
				superguard(ch, 0, "");
			}
			if (ch->in_room != NOWHERE && IS_SET(ch->specials.act, ACT_RESCUER)) {
				rescuer(ch, 0, "");
			}
			if (ch->in_room != NOWHERE && IS_SET(ch->specials.act, ACT_HELPER)) {
				helper(ch, 0, "");
			}
			if (ch->in_room != NOWHERE && IS_SET(ch->specials.act, ACT_FINISH_BLOW)) {
				finisher(ch, 0, "");
			}

		}		/* If IS_MOB(ch)  */
	}			/* for.. */
}
