-- Enemy at the Gates (30264): the ridden War Serpent (65332) needs a vehicle whose seat lets the rider steer and cast. Corrects the VehicleId set by 2026_11_29_12.
-- Rollback:
--   UPDATE `creature_template` SET `VehicleId`=1935 WHERE `entry`=65332;
-- Cause: Vehicle 1935 (taken from the hostile War Serpent 65335) has the passenger-only seat 10598 (VehicleSeat.dbc 5.4.8 flags 0x0200800F: no CAN_CONTROL 0x800, no CAN_CAST 0x20000000). The rider sits on the serpent but gets no vehicle bar and cannot fly it.
-- Source: Vehicle.dbc/VehicleSeat.dbc 5.4.8: Vehicle 1968 has one seat 10682 (flags 0x6200880B = CAN_CONTROL + CAN_CAST, attachment 21 and offsets identical to seat 10598). In the 5.4.8-based reference databases 1968 is the vehicle of War Serpent 57927, a creature of the same name and model family.
-- Evidence level: LOW for the VehicleId. No source (reference databases, Wowhead, sniff data) lists the retail VehicleId of 65332; 1968 is derived from 57927. Client result on dev with 1968: vehicle bar with Delayed Clusterbomb, the serpent flies and steers, quest 30264 completed.
UPDATE `creature_template` SET `VehicleId`=1968 WHERE `entry`=65332;
