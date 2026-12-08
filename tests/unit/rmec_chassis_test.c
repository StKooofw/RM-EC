#include "rmec_chassis.h"
#include "bench_control.h"
#include <stdio.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static void packet_for(uint8_t packet[20], unsigned int x, unsigned int y,
                       unsigned int yaw, unsigned int enable)
{
    const uint64_t packed = x | ((uint64_t)y << 11) | ((uint64_t)yaw << 22) |
        ((uint64_t)1024 << 33) | ((uint64_t)1 << 44) | ((uint64_t)enable << 46);
    for (unsigned int i = 0; i < 6U; ++i) { packet[i] = (uint8_t)(packed >> (i * 8U)); }
    uint16_t crc = rmec_remote_crc(packet, 18);
    packet[18] = (uint8_t)crc;
    packet[19] = (uint8_t)(crc >> 8);
}

int main(void)
{
    rmec_chassis_t chassis = {0};
    int16_t rpm[4];
    uint8_t packet[20] = {0, 0xa4, 0x34, 0, 1, 0x58, [18] = 0xba, [19] = 0x13};
    CHECK(rmec_remote_crc((const uint8_t *)"123456789", 9) == 0x29b1U);
    CHECK(!rmec_chassis_targets(&chassis, 0, rpm) && rpm[0] == 0);
    CHECK(rmec_chassis_ingest(&chassis, packet, sizeof packet, UINT32_MAX - 49U));
    CHECK(rmec_chassis_targets(&chassis, 49, rpm));
    CHECK(rpm[0] == 181 && rpm[1] == -181 && rpm[2] == 181 && rpm[3] == -181);
    rmec_dji_bank_t bank = {0};
    rmec_motor_pid_t pids[4] = {{.kp = 2}, {.kp = 2}, {.kp = 2}, {.kp = 2}};
    for (unsigned int i = 0; i < 4U; ++i) {
        const rmec_can_frame_t feedback = {.id = (uint16_t)(0x201U + i), .length = 8};
        CHECK(rmec_dji_accept(&bank, &feedback, 49));
    }
    rmec_can_frame_t command = rmec_bench_step(pids, &bank, rpm, 3, true);
    CHECK(command.id == 0x200 && command.data[0] == 1 && command.data[1] == 106 && command.data[2] == 0xfe);
    packet[18] ^= 1U;
    CHECK(!rmec_chassis_ingest(&chassis, packet, sizeof packet, 49));
    CHECK(!rmec_chassis_targets(&chassis, 50, rpm) && rpm[3] == 0 && chassis.links[0] == RMEC_LOST);
    command = rmec_bench_step(pids, &bank, rpm, 3, false);
    for (unsigned int i = 0; i < 8U; ++i) { CHECK(command.data[i] == 0); }
    packet_for(packet, 1684, 1024, 1024, 1);
    CHECK(rmec_chassis_ingest(&chassis, packet, sizeof packet, 51));
    CHECK(rmec_chassis_targets(&chassis, 51, rpm) && rpm[0] > 0 && rpm[1] > 0 && rpm[2] < 0 && rpm[3] < 0);
    packet_for(packet, 1024, 1024, 364, 1);
    CHECK(rmec_chassis_ingest(&chassis, packet, sizeof packet, 52));
    CHECK(rmec_chassis_targets(&chassis, 52, rpm) && rpm[0] < 0 && rpm[1] < 0 && rpm[2] < 0 && rpm[3] < 0);
    packet_for(packet, 1684, 1684, 1684, 1);
    CHECK(rmec_chassis_ingest(&chassis, packet, sizeof packet, 53));
    CHECK(rmec_chassis_targets(&chassis, 53, rpm));
    for (unsigned int i = 0; i < 4U; ++i) { CHECK(rpm[i] >= -300 && rpm[i] <= 300); }
    CHECK(chassis.next_event == 3 && chassis.events[1].state == RMEC_LOST && chassis.events[2].state == RMEC_ONLINE);
    packet_for(packet, 1685, 1024, 1024, 1);
    CHECK(!rmec_chassis_ingest(&chassis, packet, sizeof packet, 54));
    packet_for(packet, 1024, 1024, 1024, 2);
    CHECK(rmec_chassis_ingest(&chassis, packet, sizeof packet, 55) && !rmec_chassis_targets(&chassis, 55, rpm));
    packet_for(packet, 1024, 1684, 1024, 1);
    packet[12] = 2U;
    CHECK(!rmec_chassis_ingest_dbus(&chassis, packet, 56));
    CHECK(!rmec_chassis_targets(&chassis, 56, rpm) && rpm[0] == 0);
    packet[12] = 0U;
    packet[13] = 2U;
    const uint16_t crc = rmec_remote_crc(packet, 18);
    packet[18] = (uint8_t)crc;
    packet[19] = (uint8_t)(crc >> 8);
    CHECK(!rmec_chassis_ingest(&chassis, packet, sizeof packet, 57));
    CHECK(!rmec_chassis_targets(&chassis, 57, rpm) && rpm[0] == 0);
    CHECK(chassis.rejected == 4U && chassis.next_event == 3U);
    rmec_chassis_link(&chassis, 2, RMEC_LOST, 58);
    rmec_chassis_link(&chassis, 2, RMEC_LOST, 59);
    CHECK(chassis.next_event == 4 && chassis.events[3].source == 2 && chassis.events[3].ms == 58);
    return 0;
}
