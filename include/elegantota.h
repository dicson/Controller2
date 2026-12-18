void onOTAStart();
void onOTAProgress(size_t current, size_t final);
void onOTAEnd(bool success);
bool ota_setup(void);
void ota_loop(void);
extern bool ota_mode;
extern bool ota_active;
