/* What has been happening on this computer since it was switched on: see
 * nfsys.h. Nothing of it is kept, and nothing of it is sent anywhere.
 * Original code. */
#include "toolbox/nfsys.h"
#include "backup.h"
#include "kprintf.h"
#include "macroman.h"
#include "net.h"
#include "timer.h"
#include "toolbox/process.h"
#include "ui/pet.h"
#include "ui/sky.h"
#include "ui/weather.h"
#include "ui/welcome.h"
#include "ui/wm.h"
#include "vfs.h"

void NFToday(NFTodayInfo *out, int32_t size)
{
    NFTodayInfo o;
    memset(&o, 0, sizeof o);
    o.up = (int32_t)(timer_us() / 1000000);
    int celsius = 0, fish, k = weather_kind();
    static const int16_t sky[SKY_KINDS] = { [SKY_CLEAR] = 0, [SKY_FAIR] = 0, [SKY_CLOUDY] = 1, [SKY_FOG] = 2, [SKY_RAIN] = 3, [SKY_SNOW] = 4, [SKY_THUNDER] = 5 };
    o.weather = -1;
    if (k >= 0 && k < SKY_KINDS) {
        weather_now(&celsius);
        o.weather = sky[k], o.tenths = (int16_t)celsius;
        utf8_to_macroman(weather_town(), o.town, sizeof o.town);
    }
    o.bin = (int16_t)files_bin_count();
    o.cat = (int16_t)pet_today(&fish), o.fish = (int16_t)fish;
    o.opened = proc_today(&o.quitBadly, o.badly);
    o.online = net_ready();
    struct backup_status b;
    backup_get_status(&b);
    o.backup = b.last;
    struct vfs_volume *v = vfs_volume_count() ? vfs_volume(0) : NULL;
    int64_t left = v ? vfs_free_bytes(v) : -1;
    if (left >= 0)
        o.totalMB = (int32_t)(vfs_total_bytes(v) >> 20), o.freeMB = (int32_t)(left >> 20);
    utf8_to_macroman(user_name(), o.user, sizeof o.user);
    memcpy(out, &o, MIN((size_t)MAX(size, 0), sizeof o));
}

bool NFTodayOpened(int16_t index, char name[32], int16_t *times)
{
    return proc_today_name(index, name, times);
}
