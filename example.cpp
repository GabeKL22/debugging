#include "Debug.h"

int main() {
    // configure object
    dbg::Config c; 
    c.min_level = dbg::Level::debug;
    c.timestamps = true;
    c.show_location = true;

    dbg::Logger::instance().set_config(c); // allows for multiple logs

    dbg::Logger::instance().set_file("app.log");

    // older C usage
    // look into Debug.h for the different types of outputs and their colors
    DBG_INFO("Hello %s", "world");
    DBG_DEBUG("x=%d", 42);
    DBG_WARN("Low disk: %d%%", 5);
    DBG_ERR("Something failed: rc=%d", -1);
}