#pragma once
// Every number the simulation uses, in one list.
// L0 rule: numbers live in DA_Tuning, never in code. The UE wrapper fills this struct from
// DA_Tuning; the CLI and tests fill it from data/tuning.json. The defaults here are only the
// starting values for the balance pass, and the X-macro keeps name, default and doc in one place.
#include <string>

namespace morpheus {

// X(type, name, default, doc)
#define MORPHEUS_TUNING(X)                                                                                        \
    /* Time. The world advances in shifts when Ren acts (finishes a contract, rides a lift, rests), never in    \
       real time, so pausing, menus and casing a target never cost the player anything. */                      \
    X(int, shifts_per_day, 4, "Shifts in one world day")                                                         \
    /* Population */                                                                                             \
    X(int, personas_per_district, 60, "Simulated individuals per city level at genesis")                         \
    X(int, background_pop_per_district, 4000, "Statistical population per level: consumes goods, never simulated") \
    X(double, start_credits_min, 20.0, "Starting credits, poorest persona")                                      \
    X(double, start_credits_max, 400.0, "Starting credits, richest persona (scaled up by level)")                 \
    X(double, ledger_debtor_share, 0.35, "Share of personas who owe the Ledger at genesis")                       \
    X(double, debt_min, 200.0, "Smallest starting debt")                                                         \
    X(double, debt_max, 1500.0, "Largest starting debt")                                                         \
    X(double, debt_payment_frac, 0.01, "Share of debt due each day")                                              \
    X(int, default_grace_days, 3, "Days of missed payments before the Ledger calls a default")                   \
    X(double, arrival_rate, 0.35, "Daily chance a newcomer settles on a level below its genesis population") \
    X(int, ties_per_persona, 4, "Social ties made at genesis besides family")                                    \
    X(int, memory_cap, 16, "Memories a persona keeps")                                                           \
    X(int, belief_cap, 24, "Rumours a persona holds at once")                                                    \
    /* Economy */                                                                                                \
    X(double, food_per_capita_day, 1.0, "Food units one person eats per day")                                    \
    X(double, water_per_capita_day, 1.0, "Water units one person drinks per day")                                \
    X(double, meds_per_capita_day, 0.05, "Medicine units per person per day")                                    \
    X(double, parts_per_capita_day, 0.05, "Parts units per person per day")                                      \
    X(double, chems_per_capita_day, 0.03, "Chems units per person per day")                                      \
    X(double, worker_output_mult, 60.0, "People one simulated producer supplies per day (stands for a work crew)")    \
    X(double, facility_water_people, 4600.0, "People a working purifier supplies per day; water techs cover the rest")            \
    X(double, facility_decay_per_day, 0.01, "Purifier condition lost per day")                                  \
    X(double, facility_fail_chance_at_zero, 0.15, "Daily failure chance when condition is 0 (scales linearly)")  \
    X(double, facility_repair_per_mechanic_day, 0.02, "Condition a working mechanic restores per day")            \
    X(double, price_base_food, 4.0, "Base price of a food unit")                                                 \
    X(double, price_base_water, 2.0, "Base price of a water unit")                                               \
    X(double, price_base_meds, 25.0, "Base price of a medicine unit")                                            \
    X(double, price_base_parts, 18.0, "Base price of a parts unit")                                              \
    X(double, price_base_chems, 30.0, "Base price of a chems unit")                                              \
    X(double, supply_elasticity, 0.8, "How strongly a level's background supply (and imports) follows price") \
    X(double, supply_min_mult, 0.6, "Least background supply as a share of normal, when goods are cheap") \
    X(double, supply_max_mult, 1.5, "Most background supply as a share of normal, when goods are dear") \
    X(double, water_import_max, 0.12, "Most of a level's water need that can be trucked in during an outage") \
    X(double, background_trade_rate, 0.02, "Share of a level's stock that background trade moves to a dearer neighbour per day") \
    X(double, stock_cap_days, 8.0, "Stock beyond this many days of consumption spoils or is sold off-level") \
    X(double, living_cost, 5.0, "Daily rent and sundries on the bottom level (scaled by wage_level_mult)") \
    X(double, stock_days_target, 5.0, "Days of consumption a level wants in stock; prices balance around it")    \
    X(double, price_elasticity, 1.3, "How hard prices react to scarcity")                                        \
    X(double, price_min_mult, 0.4, "Floor on price as a multiple of base")                                       \
    X(double, price_max_mult, 6.0, "Cap on price as a multiple of base")                                         \
    X(double, wage_base, 14.0, "Daily wage of a labourer on the bottom level")                                   \
    X(double, wage_level_mult, 1.35, "Wage multiplier per level up the city")                                    \
    X(double, trade_volume, 300.0, "People-days of a good one merchant moves per trade action")                                  \
    X(double, fetch_volume, 400.0, "People-days of a good Ren hands over when a story branch sends him to fetch it")              \
    X(double, trade_min_margin, 0.25, "Price gap a merchant needs before moving goods")                          \
    X(double, hoard_greed_threshold, 0.75, "Merchants greedier than this hoard during shortages")                 \
    /* Needs and drives */                                                                                       \
    X(double, hunger_rise_unfed, 0.25, "Hunger gained on a day without food or water")                           \
    X(double, hunger_fall_fed, 0.15, "Hunger lost on a fed day")                                                 \
    X(double, grievance_from_shortage, 0.08, "Grievance per day while a needed good is short")                   \
    X(double, grievance_decay, 0.03, "Grievance lost per day")                                                   \
    X(double, grievance_agitate_threshold, 0.55, "Grievance above which bold personas agitate")                  \
    X(double, steal_desperation_weight, 1.6, "How much desperation drives theft")                                \
    X(double, crime_rate, 0.08, "Daily chance a Hand or Cartel member works a theft") \
    X(double, petty_crime_rate, 0.02, "Daily chance a greedy, unscrupulous persona outside the gangs steals") \
    X(double, lawless_1, 2.2, "Crime multiplier, Foundation (GDD: no Enforcers, the board is full of cheap marks)") \
    X(double, lawless_2, 1.7, "Crime multiplier, The Undertrack") \
    X(double, lawless_3, 1.0, "Crime multiplier, Freightline Docks") \
    X(double, lawless_4, 0.8, "Crime multiplier, Halo Row") \
    X(double, lawless_5, 0.5, "Crime multiplier, Glasswater Exchange") \
    X(double, offence_detect_chance, 0.45, "Chance an offence is seen and becomes a warrant")                    \
    X(double, migrate_hunger_threshold, 0.6, "Hunger above which personas consider moving level")                \
    X(double, migrate_cost, 60.0, "Credits to move one level")                                                   \
    /* Relationships and rumours */                                                                              \
    X(double, socialise_affinity_gain, 0.05, "Affinity gained per friendly meeting")                             \
    X(double, rumour_share_chance, 0.6, "Chance a belief is passed on in a meeting")                             \
    X(double, rumour_fidelity_decay, 0.85, "Fidelity kept each time a rumour is retold")                         \
    X(double, rumour_distort_chance, 0.12, "Chance a hostile teller twists a rumour about Ren")                   \
    X(double, rumour_min_fidelity, 0.15, "Rumours weaker than this are forgotten")                               \
    X(int, rumour_witnesses, 6, "Personas who see an event Ren causes in public")                                \
    X(double, grudge_from_kill, 0.9, "Grudge a close tie takes when Ren kills someone they love")                 \
    X(double, grudge_from_capture, 0.4, "Grudge a close tie takes when Ren brings someone in alive")              \
    X(double, grudge_tie_threshold, 0.45, "Affinity a tie needs before it takes a grudge")                       \
    X(double, avenger_threshold, 0.7, "Grudge above which a bold, hot-tempered persona swears to settle with Ren") \
    X(double, standing_cap, 100.0, "Standing with any organisation stays within plus or minus this")             \
    /* Factions */                                                                                               \
    X(int, faction_min_founders, 5, "Aggrieved personas sharing a cause needed to found a faction")             \
    X(double, faction_join_chance, 0.25, "Daily chance an aligned persona joins a faction")                      \
    X(double, faction_dues_per_member_day, 3.0, "Credits each member pays their faction per day")                \
    X(double, faction_cohesion_drift, 0.02, "Daily cohesion change from leadership and success")                 \
    X(double, faction_fracture_cohesion, 0.25, "Cohesion below which a big faction can split")                   \
    X(int, faction_fracture_min_members, 8, "Members needed before a faction can split")                         \
    X(int, faction_fracture_cooldown_days, 20, "Days a faction (or a new splinter) holds together before it can split") \
    X(double, faction_lost_cause_decay, 3.0, "Cohesion lost per day, in drift units, once an emergent faction's cause is gone") \
    X(double, faction_influence_per_member, 0.02, "Territorial influence one member adds on their level")         \
    X(double, faction_influence_decay, 0.01, "Influence lost per day without members")                           \
    X(double, dispute_influence_threshold, 0.25, "Influence both factions need on a level to dispute it")        \
    X(double, dispute_violence_chance, 0.15, "Daily chance of a violent clash during a dispute")                 \
    X(double, sabotage_min_aggression, 0.6, "Faction aggression needed before members sabotage") \
    X(double, sabotage_chance, 0.01, "Daily chance an aggressive member sabotages a rival level's purifier")      \
    X(int, succession_days, 3, "Days a succession dispute lasts before the world settles it")                    \
    /* Bounties (GDD "Bounty board, debt and economy"; pay ranges per level, bottom to top) */                   \
    X(double, street_pay_min_1, 150.0, "Foundation street bounty, low")                                          \
    X(double, street_pay_max_1, 600.0, "Foundation street bounty, high")                                         \
    X(double, street_pay_min_2, 400.0, "Undertrack street bounty, low")                                          \
    X(double, street_pay_max_2, 1000.0, "Undertrack street bounty, high")                                        \
    X(double, street_pay_min_3, 800.0, "Docks street bounty, low")                                               \
    X(double, street_pay_max_3, 1800.0, "Docks street bounty, high")                                             \
    X(double, street_pay_min_4, 1200.0, "Halo Row street bounty, low")                                           \
    X(double, street_pay_max_4, 2600.0, "Halo Row street bounty, high")                                          \
    X(double, street_pay_min_5, 2000.0, "Glasswater street bounty, low")                                         \
    X(double, street_pay_max_5, 4000.0, "Glasswater street bounty, high")                                        \
    X(double, org_pay_min_1, 2000.0, "Foundation organisation contract, low")                                    \
    X(double, org_pay_max_1, 3500.0, "Foundation organisation contract, high")                                   \
    X(double, org_pay_min_2, 3000.0, "Undertrack organisation contract, low")                                    \
    X(double, org_pay_max_2, 5000.0, "Undertrack organisation contract, high")                                   \
    X(double, org_pay_min_3, 4000.0, "Docks organisation contract, low")                                         \
    X(double, org_pay_max_3, 7000.0, "Docks organisation contract, high")                                        \
    X(double, org_pay_min_4, 6000.0, "Halo Row organisation contract, low")                                      \
    X(double, org_pay_max_4, 9000.0, "Halo Row organisation contract, high")                                     \
    X(double, org_pay_min_5, 8000.0, "Glasswater organisation contract, low")                                    \
    X(double, org_pay_max_5, 12000.0, "Glasswater organisation contract, high")                                  \
    X(double, hidden_warrant_pay_frac, 0.35, "Hidden warrant pay as a share of the level's street low")          \
    X(double, dead_pay_frac, 0.5, "A dead mark pays this share (GDD pay rules)")                                 \
    X(double, escaped_tier_pay_mult, 0.25, "Extra pay per tier an escaped mark has climbed")                     \
    X(int, bounty_expiry_shifts, 24, "Shifts a posted bounty stays up before the Ledger withdraws it")           \
    X(int, board_max_street, 10, "Street bounties on the board at once (GDD: up to ten)")                       \
    X(int, board_max_org, 2, "Organisation-scale contracts on the board at once")                                \
    X(int, min_decoys, 2, "Crowd members who must share a fragment with the mark (Pillar 1: decoys exist)")      \
    X(double, rival_capture_chance, 0.004, "Per-shift chance, per rival hunter on the level, of taking an unaccepted bounty")          \
    X(int, mark_flee_cooldown_shifts, 8, "Shifts a mark lies low after moving before they can move again") \
    X(double, mark_flee_chance, 0.01, "Per-shift chance a wanted mark moves level")                              \
    X(double, standing_capture, 4.0, "Ledger Standing for delivering a mark")                                    \
    X(double, standing_release, -6.0, "Ledger Standing for releasing a mark for a bribe")                        \
    X(double, standing_faction_hit, -8.0, "Standing lost with the mark's faction when Ren takes them")           \
    X(double, escape_fee_frac, 0.25, "Escape fee as a share of the quoted pay (GDD Money out); charged by the game")  \
    X(double, bribe_frac, 0.6, "A mark's bribe as a share of their alive pay, capped by their credits")          \
    /* Director */                                                                                               \
    X(int, director_offers_per_shift, 3, "Most new board entries the director surfaces per shift")              \
    X(double, director_thread_boost, 0.6, "Score bonus for continuing a storyline already on the board")         \
    X(double, director_tension_decay, 0.85, "Tension kept each shift")                                          \
    /* Wards (STREAMING.md section 2). The grid itself comes from the editor's building data;             \
       ward_sim_* only shape the stand-in grid Morpheus builds when it runs without the game. */             \
    X(double, ward_ring_width_m, 2000.0, "Width of each ward ring around the level's centre; wider means fewer wards") \
    X(double, ward_outskirts_frac, 0.25, "A ring segment is outskirts below this share of the level's median building density per segment") \
    X(int, populated_wards_per_level, 6, "Wards per level with residents and stories; the rest are crowd only (4-8 until testing)") \
    X(int, ward_sim_rings, 3, "Stand-in grid: rings per level, counting the core, when no building data is loaded") \
    X(int, ward_sim_buildings, 900, "Stand-in grid: buildings per level, densest at the centre")              \
    X(double, ward_wealth_band_step, 0.25, "Starting credits of a promoted resident: extra share per band above lower city") \
    X(double, ward_wealth_ring_step, 0.15, "Starting credits of a promoted resident: share lost per ring out from the core") \
    /* Residents and promotion (STREAMING.md section 4) */                                                   \
    X(int, residents_per_ward, 20, "Real people a populated ward holds before promoted residents start fading back") \
    X(int, promotions_per_ward_shift, 1, "Crowd members one ward can promote per shift")                        \
    X(int, promotions_pool, 12, "City-wide promotions available; refilled daily")                              \
    X(int, promotions_pool_refill, 4, "Promotions added back to the pool each day, up to promotions_pool")     \
    X(int, resident_forget_days, 10, "Days without Ren before an untroubled promoted resident can fade")       \
    X(double, crowd_incident_unrest, 0.01, "Unrest added to a level when Ren hurts someone in the crowd")      \
    /* Story slots (STREAMING.md section 5): how many contracts run as full branching stories. Every part     \
       costs generated lines and sim attention, so these set the engine's load. Raise for more stories. */     \
    X(int, story_active_max, 1, "Contracts running as full stories at once: 1 low, 2 mid, 3 high tier")       \
    X(int, story_cast_max, 12, "NPCs holding a part across all active stories (the marks always do)")          \
    X(int, gossip_from_skeletons, 1, "1: simmering stories surface as gossip in nearby barks")               \
    X(int, story_witnesses_max, 3, "Most witnesses one story asks")                                             \
    X(int, crowd_voices_per_level, 4, "NPCs per level outside any story who get generated barks")

struct Tuning {
#define MORPHEUS_DECLARE(type, name, def, doc) type name = def;
    MORPHEUS_TUNING(MORPHEUS_DECLARE)
#undef MORPHEUS_DECLARE

    /** Set one value by key. Returns false for an unknown key. */
    bool Set(const std::string& key, double value);
    /** Read a flat JSON object of numbers ({"key": 1.5, ...}); unknown keys are errors. */
    bool LoadJson(const std::string& text, std::string* error);
    /** All values as a flat JSON object, with docs as a sibling "_doc" object omitted. */
    std::string ToJson() const;

    double StreetPayMin(int level) const;
    double StreetPayMax(int level) const;
    double OrgPayMin(int level) const;
    double OrgPayMax(int level) const;
    double Lawless(int level) const;
};

} // namespace morpheus
