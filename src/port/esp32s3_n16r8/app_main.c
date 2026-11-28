/*
 * ESP-IDF calls app_main() (in its "main" task, scheduler already running)
 * instead of main(). The project's entry is the shared src/main.c.
 */
int main(void);
void app_main(void);

void app_main(void)
{
    (void)main();
}
