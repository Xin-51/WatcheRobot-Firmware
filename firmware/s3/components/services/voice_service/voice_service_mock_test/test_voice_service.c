/* ==================== mock_test.c ==================== */
/*
 * - Mock 硬件接口: hal_audio, hal_button, ws_send_audio, wake word
 * - voice_service 状态机逻辑保留原工程风格
 * - 单元测试包括按钮、超时、唤醒词触发
 * - 状态机切换日志打印
 * 
 * 使用方法:
 *   gcc mock_test.c -o mock_test -lm
 *   ./mock_test
 */

#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include <math.h>

/* ----------------- Mock Hardware ----------------- */

static void (*button_cb)(bool pressed) = NULL;

/* Audio */
int hal_audio_start(void) { printf("[MOCK] hal_audio_start\n"); return 0; }
int hal_audio_stop(void) { printf("[MOCK] hal_audio_stop\n"); return 0; }
int hal_audio_read(uint8_t *buf, int len) { memset(buf, 0, len); return len; }

/* WebSocket */
int ws_send_audio(const uint8_t *data, int len) { 
    (void)data; (void)len; 
    printf("[MOCK] ws_send_audio %d bytes\n", len); 
    return 0; 
}
int ws_send_audio_end(void) { printf("[MOCK] ws_send_audio_end\n"); return 0; }

/* Button */
int hal_button_init(void (*cb)(bool pressed)) { 
    button_cb = cb; 
    printf("[MOCK] hal_button_init\n"); 
    return 0; 
}
void hal_button_deinit(void) { button_cb = NULL; printf("[MOCK] hal_button_deinit\n"); }
bool hal_button_io_ready(void) { return true; }
void hal_button_poll(void) {}

/* Wake word: 修正这里，触发状态机 */
void mock_trigger_wake_word(void) {
    printf("[MOCK] Wake word triggered\n");
    if(button_cb) button_cb(true); // 按钮回调模拟
}

/* ----------------- Voice Service ----------------- */

typedef enum { VOICE_STATE_IDLE = 0, VOICE_STATE_RECORDING } voice_state_t;
typedef enum { VOICE_EVENT_BUTTON_PRESS, VOICE_EVENT_BUTTON_RELEASE, VOICE_EVENT_TIMEOUT, VOICE_EVENT_WAKE_WORD } voice_event_t;

typedef struct {
    int record_count;
    int encode_count;
    int error_count;
    int current_state;
} voice_stats_t;

static voice_state_t g_state;
static voice_stats_t g_stats;
static bool g_recording_triggered_by_wake_word = false;

/* 初始化状态机 */
void voice_recorder_init(void) {
    g_state = VOICE_STATE_IDLE;
    memset(&g_stats, 0, sizeof(g_stats));
    g_recording_triggered_by_wake_word = false;
    printf("[LOG] voice_recorder_init -> state IDLE\n");
}

/* 获取当前状态 */
voice_state_t voice_recorder_get_state(void) { return g_state; }

/* 重置统计信息 */
void voice_recorder_reset_stats(void) { 
    memset(&g_stats, 0, sizeof(g_stats));
    printf("[LOG] stats reset\n");
}

/* 获取统计信息 */
void voice_recorder_get_stats(voice_stats_t *out_stats) { if(out_stats) *out_stats = g_stats; }

/* 事件处理 */
void voice_recorder_process_event(voice_event_t event) {
    printf("[LOG] Event received: %d, state=%d\n", event, g_state);
    switch(g_state){
        case VOICE_STATE_IDLE:
            if(event==VOICE_EVENT_BUTTON_PRESS || event==VOICE_EVENT_WAKE_WORD){
                g_state = VOICE_STATE_RECORDING;
                g_recording_triggered_by_wake_word = (event==VOICE_EVENT_WAKE_WORD);
                printf("[LOG] state -> RECORDING (%s)\n", g_recording_triggered_by_wake_word?"wake word":"button");
            }
            break;
        case VOICE_STATE_RECORDING:
            if(event==VOICE_EVENT_BUTTON_RELEASE || event==VOICE_EVENT_TIMEOUT){
                g_state = VOICE_STATE_IDLE;
                g_stats.record_count++;
                printf("[LOG] state -> IDLE, record_count=%d\n", g_stats.record_count);
                g_recording_triggered_by_wake_word = false;
            }
            break;
    }
}

/* ----------------- 测试辅助宏 ----------------- */
#define ASSERT_EQUAL_INT(a,b) \
    if ((a)!=(b)) { \
        printf("FAIL: %s != %s (%d != %d)\n", #a,#b,(a),(b)); \
    } else { \
        printf("PASS: %s == %s (%d)\n", #a,#b,(a)); \
    }

/* ----------------- 测试用例 ----------------- */
void test_initial_state() {
    printf("\n=== Test 1: Initial state ===\n");
    voice_recorder_init();
    ASSERT_EQUAL_INT(voice_recorder_get_state(), VOICE_STATE_IDLE);
}

void test_button_start_stop() {
    printf("\n=== Test 2: Button press/release ===\n");
    voice_recorder_init();
    voice_recorder_process_event(VOICE_EVENT_BUTTON_PRESS);
    ASSERT_EQUAL_INT(voice_recorder_get_state(), VOICE_STATE_RECORDING);
    voice_recorder_process_event(VOICE_EVENT_BUTTON_RELEASE);
    ASSERT_EQUAL_INT(voice_recorder_get_state(), VOICE_STATE_IDLE);
}

void test_timeout_stop() {
    printf("\n=== Test 3: Timeout stop ===\n");
    voice_recorder_init();
    voice_recorder_process_event(VOICE_EVENT_BUTTON_PRESS);
    voice_recorder_process_event(VOICE_EVENT_TIMEOUT);
    ASSERT_EQUAL_INT(voice_recorder_get_state(), VOICE_STATE_IDLE);
}

void test_wake_word() {
    printf("\n=== Test 4: Wake Word Trigger ===\n");
    voice_recorder_init();
    voice_recorder_process_event(VOICE_EVENT_WAKE_WORD); // 修正后直接触发状态机
    ASSERT_EQUAL_INT(voice_recorder_get_state(), VOICE_STATE_RECORDING);
    voice_recorder_process_event(VOICE_EVENT_BUTTON_RELEASE);
    ASSERT_EQUAL_INT(voice_recorder_get_state(), VOICE_STATE_IDLE);
}

void test_record_count() {
    printf("\n=== Test 5: Record count increment ===\n");
    voice_recorder_init();
    voice_stats_t stats;
    voice_recorder_get_stats(&stats);
    int before = stats.record_count;

    voice_recorder_process_event(VOICE_EVENT_BUTTON_PRESS);
    voice_recorder_process_event(VOICE_EVENT_BUTTON_RELEASE);

    voice_recorder_get_stats(&stats);
    ASSERT_EQUAL_INT(stats.record_count, before + 1);
}

void test_stats_reset() {
    printf("\n=== Test 6: Stats reset ===\n");
    voice_recorder_init();
    voice_recorder_process_event(VOICE_EVENT_BUTTON_PRESS);
    voice_recorder_process_event(VOICE_EVENT_BUTTON_RELEASE);

    voice_recorder_reset_stats();
    voice_recorder_get_stats(&g_stats);
    ASSERT_EQUAL_INT(g_stats.record_count, 0);
    ASSERT_EQUAL_INT(g_stats.encode_count, 0);
    ASSERT_EQUAL_INT(g_stats.error_count, 0);
}

/* ----------------- Main ----------------- */
int main() {
    test_initial_state();
    test_button_start_stop();
    test_timeout_stop();
    test_wake_word();
    test_record_count();
    test_stats_reset();

    printf("\n=== All tests done ===\n");
    return 0;
}
