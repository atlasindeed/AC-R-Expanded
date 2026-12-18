# SYNTHETIC, NON-CANONICAL Game IV integration fixture, content v6.
# campaign ID version; org ID strength; region ID initial-controller
campaign fixture.game4 7
org fixture.civil 50
org fixture.commercial 65
org fixture.independent 30
region fixture.industrial fixture.civil
region fixture.corridor fixture.independent
# contract ID native-ID region employer operation open expires duration reward changes-control trust-min trust-success trust-failure trust-abort
contract fixture.defend C1 fixture.industrial fixture.civil fixture.power 0 2 1 48000 1 0 5 -3 -2
contract fixture.seize C1 fixture.industrial fixture.commercial fixture.power 0 2 1 50000 1 0 5 -3 -2
contract fixture.patrol C10 fixture.corridor fixture.independent fixture.patrol 0 3 2 32000 0 0 5 -3 -2
contract fixture.followup C1 fixture.industrial fixture.civil fixture.followup 1 6 1 27000 0 5 5 -3 -2
contract fixture.recovery C10 fixture.corridor fixture.independent fixture.recovery 2 10 1 15000 0 0 5 -3 -2
# Rule demonstration: final narrative and even phase labels are NOT canon.
contract fixture.postwork C10 fixture.corridor fixture.independent fixture.postwork 0 4294967295 1 12000 0 0 2 -1 -1
gate fixture.postwork fixture.postgame
# Once-only rules, priority descending, then stable ID ascending. Conditions AND.
rule fixture.opening 100
when fixture.opening phase_is - -
effect fixture.opening phase fixture.employment -
rule fixture.civil_route 90
when fixture.civil_route contract_is fixture.defend 4
when fixture.civil_route trust_ge fixture.civil 5
when fixture.civil_route controller_is fixture.industrial fixture.civil
effect fixture.civil_route political_delta fixture.civil 15
effect fixture.civil_route flag fixture.civil_record -
effect fixture.civil_route notice fixture.civil_operation_news -
rule fixture.commercial_route 90
when fixture.commercial_route contract_is fixture.seize 4
when fixture.commercial_route controller_is fixture.industrial fixture.commercial
effect fixture.commercial_route political_delta fixture.commercial 15
effect fixture.commercial_route flag fixture.commercial_record -
effect fixture.commercial_route notice fixture.commercial_operation_news -
rule fixture.civil_ending_rule 80
when fixture.civil_ending_rule flag_set fixture.civil_record -
when fixture.civil_ending_rule tick_ge - 2
when fixture.civil_ending_rule ending_is - -
effect fixture.civil_ending_rule ending fixture.civil_settlement -
effect fixture.civil_ending_rule phase fixture.settlement -
effect fixture.civil_ending_rule flag fixture.postgame -
rule fixture.commercial_ending_rule 80
when fixture.commercial_ending_rule flag_set fixture.commercial_record -
when fixture.commercial_ending_rule tick_ge - 2
when fixture.commercial_ending_rule ending_is - -
effect fixture.commercial_ending_rule ending fixture.commercial_settlement -
effect fixture.commercial_ending_rule phase fixture.settlement -
effect fixture.commercial_ending_rule flag fixture.postgame -
rule fixture.independent_ending_rule 50
when fixture.independent_ending_rule tick_ge - 2
when fixture.independent_ending_rule ending_is - -
effect fixture.independent_ending_rule ending fixture.independent_settlement -
effect fixture.independent_ending_rule phase fixture.settlement -
effect fixture.independent_ending_rule flag fixture.postgame -
rule fixture.garage_record 20
when fixture.garage_record event_seen - 12
effect fixture.garage_record flag fixture.maintenance_record -
effect fixture.garage_record notice fixture.maintenance_notice -
rule fixture.postwork_notice 10
when fixture.postwork_notice contract_is fixture.postwork 4
when fixture.postwork_notice flag_set fixture.postgame -
effect fixture.postwork_notice notice fixture.career_continues -
# Stable IDs are distinct from native fighter slots, names, and ranks.
# raven ID callsign affiliation initial-order (0 = no official Arena)
raven fixture.raven.ash ASH fixture.commercial 1
raven fixture.raven.lynx LYNX fixture.civil 2
raven fixture.raven.kite KITE fixture.independent 0
# Arena envelopes are generated only when a challenge is confirmed.
contract fixture.arena_ash C36 fixture.corridor fixture.independent fixture.ash_bout 0 4294967295 1 10000 0 0 0 0 0
arena fixture.arena_ash fixture.raven.ash
contract fixture.arena_lynx C38 fixture.corridor fixture.independent fixture.lynx_bout 0 4294967295 1 12000 0 0 0 0 0
arena fixture.arena_lynx fixture.raven.lynx
contract fixture.ash_field C37 fixture.corridor fixture.independent fixture.ash_intercept 0 60 1 24000 0 0 3 -1 -1
field fixture.ash_field fixture.raven.ash
gate fixture.ash_field fixture.ash_field_open
rule fixture.ash_challenge_record 40
when fixture.ash_challenge_record arena_wins_ge fixture.raven.ash 1
when fixture.ash_challenge_record raven_fate_is fixture.raven.ash 1
effect fixture.ash_challenge_record flag fixture.ash_field_open -
effect fixture.ash_challenge_record notice fixture.ash_arena_news -
# Death is a specific authored outcome, never implied by depleted AP.
rule fixture.ash_confirmed_fate 60
when fixture.ash_confirmed_fate contract_is fixture.ash_field 4
when fixture.ash_confirmed_fate raven_fate_is fixture.raven.ash 1
effect fixture.ash_confirmed_fate raven_fate fixture.raven.ash 4
effect fixture.ash_confirmed_fate notice fixture.ash_field_news -
# Career policy: 1=D, 2=C, 3=B, 4=A, 5=S. Distinct successful templates.
promotion 2 1
promotion 3 3
promotion 4 5
promotion 5 7
license fixture.followup 2
specialty fixture.defend defense
specialty fixture.seize assault
specialty fixture.patrol patrol
specialty fixture.followup assault
specialty fixture.recovery patrol
specialty fixture.postwork patrol
specialty fixture.ash_field interception
# Recurring template ID, cooldown after settlement/closure, offer window.
repeat fixture.postwork 1 3
rule fixture.career_certified 25
when fixture.career_certified license_ge - 2
when fixture.career_certified specialization_ge defense 1
effect fixture.career_certified notice fixture.defense_credential -
# agreement ID, recurring template, license, trust, bonus, breach trust cost.
contract fixture.retainer_work C10 fixture.corridor fixture.independent fixture.retainer_op 0 4294967295 1 10000 0 0 1 -1 -1
repeat fixture.retainer_work 1 3
specialty fixture.retainer_work patrol
agreement fixture.retainer fixture.retainer_work 2 0 3000 4
# Stable product ID, organization, adapter category/part index, initially available.
product fixture.test_weapon fixture.commercial 5 2 0
rule fixture.test_release 70
when fixture.test_release agreement_is fixture.retainer 1
when fixture.test_release contract_is fixture.retainer_work 4
effect fixture.test_release product_release fixture.test_weapon 1
effect fixture.test_release notice fixture.product_trial_complete -
rule fixture.test_withdraw 70
when fixture.test_withdraw agreement_is fixture.retainer 2
when fixture.test_withdraw product_is fixture.test_weapon 1
effect fixture.test_withdraw product_release fixture.test_weapon 0

# Optional consort: job, persistent Raven, fee (all terminal outcomes).
contract fixture.wing C39 fixture.corridor fixture.independent fixture.wing_op 10 20 1 18000 0 0 2 -1 -1
consort fixture.wing fixture.raven.lynx 4000
repeat fixture.wing 1 5
specialty fixture.wing assault
rule fixture.wing_report 40
when fixture.wing_report consort_result_is fixture.raven.lynx 1
when fixture.wing_report contract_is fixture.wing 4
effect fixture.wing_report notice fixture.wing_success -
# A downed AC is not confirmed death. This fixture reports a missing pilot.
rule fixture.wing_missing 50
when fixture.wing_missing consort_result_is fixture.raven.lynx 3
when fixture.wing_missing raven_fate_is fixture.raven.lynx 1
effect fixture.wing_missing raven_fate fixture.raven.lynx 2

equipment fixture.test_weapon fixture.trial moa.hand.2 moa.hand.2 hand.rigid 5000 5000 7
sponsor fixture.test_weapon fixture.retainer fixture.trial_award 20
