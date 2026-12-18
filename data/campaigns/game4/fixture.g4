# SYNTHETIC, NON-CANONICAL Game IV integration fixture, schema v1.
# campaign ID version; org ID strength; region ID initial-controller
campaign fixture.game4 1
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
