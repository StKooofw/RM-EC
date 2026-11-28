#include "rmec_services.h"
#define CHECK(test) do { if (!(test)) { return __LINE__; } } while (0)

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
    return 0;
}
