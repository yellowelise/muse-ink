#pragma once
#include "noise_control.h"
#include <mutex>
#include <string>

// One worker, one bounded transfer. The generation protects a later request
// from a late callback after cancellation. No chat or unrelated VM files.
namespace inkvm {
using std::string;
static struct {
    std::mutex guard;
    uintptr_t generation = 0;
    int status = 0;
    bool complete = false;
    string body;
} rx;

static void receive(void *context, int status, const uint8_t *bytes, size_t n, bool end) {
    std::lock_guard lock(rx.guard);
    if (reinterpret_cast<uintptr_t>(context) != rx.generation || rx.complete)
        return;
    if (status)
        rx.status = status;
    if (n > 3072 - rx.body.size()) {
        rx.status = -1;
        rx.complete = true;
        return;
    }
    if (n)
        rx.body.append(reinterpret_cast<const char *>(bytes), n);
    rx.complete = end || status < 0;
}
static int request(const string &path, string &response, const string &body = "", const string &type = "") {
    void *context;
    {
        std::lock_guard lock(rx.guard);
        context = reinterpret_cast<void *>(++rx.generation);
        rx.complete = false;
        rx.body.clear();
        rx.status = 0;
    }
    bool post = !body.empty();
    const char *headers[] = {post ? "Content-Type" : "Range", post ? type.c_str() : "bytes=0-3072", nullptr};
    auto id = noise_ctrl_req_open(post ? "POST" : "GET", path.c_str(), headers, !post, receive, context);
    if (!id)
        return 0;
    if (!post || noise_ctrl_req_send(id, body.data(), body.size(), true, 1000)) {
        for (int i = 0; i < 100; i++) {
            vTaskDelay(pdMS_TO_TICKS(50));
            std::lock_guard lock(rx.guard);
            if (rx.complete) {
                response = rx.body;
                return rx.status;
            }
        }
    }
    noise_ctrl_req_cancel(id);
    return -1;
}

static int receipt(const string &folder, const string &json) {
    const string boundary = "Ink" + std::to_string(esp_random());
    auto field = [&](const string &key, const string &value) {
        return "--" + boundary + "\r\nContent-Disposition: form-data; name=\"" + key + "\"\r\n\r\n" + value +
               "\r\n";
    };
    string body = field("path", folder + "status.json") + field("overwrite", "true") +
                  field("create_parent", "true") + "--" + boundary +
                  "\r\nContent-Disposition: form-data; name=\"file\"; filename=\"status.json\"\r\n"
                  "Content-Type: application/json\r\n\r\n" +
                  json + "\r\n--" + boundary + "--\r\n";
    string reply;
    return request("/fs/upload", reply, body, "multipart/form-data; boundary=" + boundary);
}
} // namespace inkvm
