enum ggml_log_level {
  GGML_LOG_LEVEL_NONE
};

typedef void (*ggml_log_callback)(enum ggml_log_level level,
                                  const char *text, void *user_data);

void llama_log_set(ggml_log_callback callback, void *user_data);

static void callback(ggml_log_level, const char *, void *) {}

void probe() {
  llama_log_set(callback, 0);
}
