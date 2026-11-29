#include "rmec_services.h"
#include <stdio.h>

#define CHECK(test) do { if (!(test)) { \
    fprintf(stderr, "%s:%d: %s\n", __func__, __LINE__, #test); return 1; \
} } while (0)

static bool group_matches(const rmec_motor_service_t *service, uint8_t first_id,
                          uint16_t can_id, const uint16_t expected[4])
{
    rmec_can_frame_t frame;
    if (!rmec_motor_group(service, first_id, true, &frame) || frame.id != can_id ||
        frame.length != 8U) {
        return false;
    }
    for (unsigned int slot = 0; slot < 4U; ++slot) {
        const uint16_t word = (uint16_t)(((uint16_t)frame.data[2U * slot] << 8) |
                                         frame.data[2U * slot + 1U]);
        if (word != expected[slot]) { return false; }
    }
    return true;
}

static bool event_matches(const rmec_event_log_t *log, unsigned int index,
                          uint16_t source, rmec_link_t state, uint32_t now)
{
    rmec_event_t event;
    return rmec_log_read(log, index, &event) && event.source == source &&
           event.state == state && event.ms == now;
}

static int test_motor_service_multiconfig(void)
{
    rmec_motor_service_t current = {
        .configured = (1U << 1) | (1U << 4) | (1U << 7),
        .models = {[4] = RMEC_DJI_C610},
    };
    rmec_motor_service_t voltage = {.configured = (1U << 0) | (1U << 6), .gm6020 = true};
    rmec_event_log_t current_log = {0}, voltage_log = {0};
    rmec_can_frame_t rx = {.id = 0x205, .length = 8, .data = {[1] = 5, [6] = 77}};

    /* The same CAN ID means current-bus ID 5 and voltage-bus ID 1. */
    CHECK(rmec_motor_receive(&current, &rx, 100, &current_log));
    CHECK(voltage.watchdogs[0].state == RMEC_LINK_WAITING && voltage_log.count == 0U);
    rx.data[1] = 1;
    CHECK(rmec_motor_receive(&voltage, &rx, 101, &voltage_log));
    CHECK(current.feedback[4].angle == 5 && current.feedback[4].temperature == 0);
    CHECK(voltage.feedback[0].angle == 1 && voltage.feedback[0].temperature == 77);
    rx.id = 0x20b;
    CHECK(!rmec_motor_receive(&current, &rx, 104, &current_log));
    CHECK(rmec_motor_receive(&voltage, &rx, 104, &voltage_log));
    rx.id = 0x208;
    CHECK(rmec_motor_receive(&current, &rx, 105, &current_log));
    rx.id = 0x202;
    CHECK(rmec_motor_receive(&current, &rx, 106, &current_log));

    CHECK(rmec_motor_request(&current, 5, 12000));
    CHECK(rmec_motor_request(&current, 8, -300) && rmec_motor_request(&current, 2, 400));
    CHECK(rmec_motor_request(&voltage, 1, 21000) && rmec_motor_request(&voltage, 7, 26000));
    const uint16_t current_first[] = {0, 400, 0, 0};
    const uint16_t current_second_before[] = {10000, 0, 0, (uint16_t)-300};
    const uint16_t current_second_offline[] = {0, 0, 0, (uint16_t)-300};
    const uint16_t current_second_rearmed[] = {1234, 0, 0, (uint16_t)-300};
    const uint16_t voltage_first[] = {21000, 0, 0, 0};
    const uint16_t voltage_second[] = {0, 0, 25000, 0};
    CHECK(group_matches(&current, 5, 0x1ff, current_second_before));
    CHECK(group_matches(&voltage, 1, 0x1ff, voltage_first));

    rmec_motor_poll(&current, 109, 10, false, &current_log);
    CHECK(group_matches(&current, 5, 0x1ff, current_second_before));
    rmec_motor_poll(&current, 110, 10, false, &current_log);
    rmec_motor_poll(&voltage, 110, 10, false, &voltage_log);
    CHECK(current.watchdogs[4].state == RMEC_LINK_OFFLINE && current.requests[4] == 0);
    CHECK(!rmec_motor_request(&current, 5, 999));
    CHECK(group_matches(&current, 5, 0x1ff, current_second_offline));
    CHECK(group_matches(&current, 1, 0x200, current_first));
    CHECK(group_matches(&voltage, 1, 0x1ff, voltage_first));
    CHECK(group_matches(&voltage, 5, 0x2ff, voltage_second));

    rx.id = 0x205;
    rx.length = 7;
    CHECK(!rmec_motor_receive(&current, &rx, 110, &current_log));
    CHECK(current.watchdogs[4].state == RMEC_LINK_OFFLINE);
    CHECK(group_matches(&current, 5, 0x1ff, current_second_offline));
    rx.length = 8;
    CHECK(rmec_motor_receive(&current, &rx, 111, &current_log));
    CHECK(current.watchdogs[4].state == RMEC_LINK_ONLINE && current.requests[4] == 0);
    CHECK(group_matches(&current, 5, 0x1ff, current_second_offline));
    CHECK(rmec_motor_request(&current, 5, 1234));
    CHECK(group_matches(&current, 5, 0x1ff, current_second_rearmed));
    CHECK(group_matches(&current, 1, 0x200, current_first));
    CHECK(group_matches(&voltage, 1, 0x1ff, voltage_first));
    CHECK(group_matches(&voltage, 5, 0x2ff, voltage_second));

    CHECK(current_log.count == 5U);
    CHECK(event_matches(&current_log, 0, 5, RMEC_LINK_ONLINE, 100));
    CHECK(event_matches(&current_log, 1, 8, RMEC_LINK_ONLINE, 105));
    CHECK(event_matches(&current_log, 2, 2, RMEC_LINK_ONLINE, 106));
    CHECK(event_matches(&current_log, 3, 5, RMEC_LINK_OFFLINE, 110));
    CHECK(event_matches(&current_log, 4, 5, RMEC_LINK_ONLINE, 111));
    CHECK(voltage_log.count == 2U);
    CHECK(event_matches(&voltage_log, 0, 1, RMEC_LINK_ONLINE, 101));
    CHECK(event_matches(&voltage_log, 1, 7, RMEC_LINK_ONLINE, 104));
    return 0;
}

int main(void)
{
    unsigned int storage = 0, input = 17, output = 91;
    rmec_topic_t topic = {.storage = &storage, .size = sizeof storage, .sequence = UINT32_MAX};
    rmec_topic_registration_t table[1] = {0};
    rmec_topic_t other = {.storage = &output, .size = sizeof output};
    CHECK(rmec_topic_register(table, 1, 7, &topic));
    CHECK(rmec_topic_find(table, 1, 7) == &topic && !rmec_topic_find(table, 1, 0));
    CHECK(!rmec_topic_register(table, 1, 7, &other) && !rmec_topic_register(table, 1, 8, &other));
    rmec_subscription_t first = {0}, second = {0};
    CHECK(rmec_topic_read(&topic, &first, &output, 0, 5) == RMEC_TOPIC_EMPTY && output == 91);
    rmec_topic_publish(&topic, &input, UINT32_MAX - 2U);
    input = 42;
    CHECK(rmec_topic_read(&topic, &first, &output, 1, 5) == RMEC_TOPIC_NEW && output == 17);
    CHECK(first.sequence == 0 && rmec_topic_read(&topic, &first, &output, 1, 5) == RMEC_TOPIC_SAME);
    CHECK(rmec_topic_read(&topic, &second, &output, 2, 5) == RMEC_TOPIC_STALE && !second.seen);
    CHECK(rmec_topic_read(&topic, &second, &output, 2, 0) == RMEC_TOPIC_NEW && output == 17);
    rmec_topic_publish(&topic, &input, 3);
    CHECK(rmec_topic_read(&topic, &first, &output, 3, 5) == RMEC_TOPIC_NEW && output == 42);

    rmec_event_log_t log = {0};
    rmec_motor_service_t bus = {.configured = 0x13, .models = {[4] = RMEC_DJI_C610}};
    rmec_can_frame_t rx = {.id = 0x201, .length = 8};
    rmec_can_frame_t tx;
    CHECK(!rmec_motor_request(&bus, 1, 500));
    CHECK(rmec_motor_receive(&bus, &rx, UINT32_MAX - 4U, &log));
    rx.id = 0x202;
    CHECK(rmec_motor_receive(&bus, &rx, 1, &log));
    rx.id = 0x205;
    rx.data[6] = 77;
    CHECK(rmec_motor_receive(&bus, &rx, 2, &log) && bus.feedback[4].temperature == 0);
    CHECK(rmec_motor_request(&bus, 1, 500) && rmec_motor_request(&bus, 2, -1));
    CHECK(rmec_motor_request(&bus, 5, 12000));
    CHECK(rmec_motor_group(&bus, 1, true, &tx) && tx.id == 0x200 && tx.data[1] == 0xf4 && tx.data[3] == 0xff);
    CHECK(rmec_motor_group(&bus, 5, true, &tx) && tx.id == 0x1ff && tx.data[0] == 0x27 && tx.data[1] == 0x10);
    rmec_motor_poll(&bus, 5, 10, false, &log);
    CHECK(bus.watchdogs[0].state == RMEC_LINK_OFFLINE && bus.watchdogs[1].state == RMEC_LINK_ONLINE);
    CHECK(rmec_motor_group(&bus, 1, true, &tx) && tx.data[0] == 0 && tx.data[1] == 0 && tx.data[3] == 0xff);
    rx.id = 0x201;
    rx.length = 7;
    CHECK(!rmec_motor_receive(&bus, &rx, 6, &log));
    rx.length = 8;
    CHECK(rmec_motor_receive(&bus, &rx, 6, &log) && bus.requests[0] == 0);
    rmec_event_t event;
    CHECK(rmec_log_read(&log, 3, &event) && event.source == 1 && event.state == RMEC_LINK_OFFLINE && event.ms == 5);
    CHECK(rmec_log_read(&log, 4, &event) && event.source == 1 && event.state == RMEC_LINK_ONLINE);
    rmec_motor_poll(&bus, 7, 10, true, &log);
    CHECK(bus.requests[4] == 0 && bus.watchdogs[4].state == RMEC_LINK_OFFLINE);
    rmec_motor_service_t gm = {.configured = 0x40, .gm6020 = true};
    rx.id = 0x20b;
    CHECK(rmec_motor_receive(&gm, &rx, 8, NULL) && rmec_motor_request(&gm, 7, 123));
    CHECK(rmec_motor_group(&gm, 5, true, &tx) && tx.id == 0x2ff && tx.data[5] == 123 && tx.data[7] == 0);
    CHECK(rmec_motor_group(&gm, 5, false, &tx) && tx.data[5] == 0);
    rmec_daemon_t link = {0};
    for (uint32_t i = 10; i < 40; ++i) {
        rmec_daemon_feed(&link, i, 99, &log);
        rmec_daemon_poll(&link, i, 1, true, 99, &log);
    }
    CHECK(log.count == RMEC_LOG_CAPACITY && rmec_log_read(&log, 0, &event) && event.ms == 32);
    CHECK(rmec_log_read(&log, 15, &event) && event.ms == 39 && event.state == RMEC_LINK_OFFLINE);
    CHECK(!rmec_log_read(&log, 16, &event));
    return test_motor_service_multiconfig();
}
