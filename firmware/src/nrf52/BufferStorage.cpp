#include "common/MessageBuffer.h"
#include <Adafruit_LittleFS.h>
#include <InternalFileSystem.h>

using namespace Adafruit_LittleFS_Namespace;

static constexpr const char *DIR = "/msgbuf";
static constexpr const char *FILE_NAME = "/msgbuf/buf.dat";

bool BufferStorage::begin()
{
    return InternalFS.begin() && (InternalFS.exists(DIR) || InternalFS.mkdir(DIR));
}

size_t BufferStorage::load(uint8_t *data, size_t maxLen)
{
    File file(InternalFS);
    if (!InternalFS.exists(FILE_NAME) || !file.open(FILE_NAME, FILE_O_READ))
        return 0;
    const int len = file.read(data, maxLen);
    file.close();
    return len > 0 ? len : 0;
}

bool BufferStorage::save(const uint8_t *data, size_t len)
{
    if (len == 0)
        return !InternalFS.exists(FILE_NAME) || InternalFS.remove(FILE_NAME);

    // LittleFS is copy-on-write: the old content stays valid until close() commits
    File file(InternalFS);
    if (!file.open(FILE_NAME, FILE_O_WRITE))
        return false;
    const bool ok = file.seek(0) && file.write(data, len) == len && file.truncate(len);
    file.close();
    return ok;
}
