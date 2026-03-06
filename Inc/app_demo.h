#ifndef APP_DEMO_H
#define APP_DEMO_H

void app_demo_init(void);
void app_demo_tick(void);

/* Compatibility wrappers for legacy phase entry points. */
void app_phase2_init(void);
void app_phase2_tick(void);

#endif /* APP_DEMO_H */
