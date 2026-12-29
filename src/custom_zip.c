/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file custom_zip.c
 *     Shared helpers for reading a level's mapNNNNN.zip and mapNNNNN.*.zip
 *     bundles (custom sprites/icons/lenses, and custom sounds/speech).
 * @par Purpose:
 *     Factored out of custom_sprites.c so non-sprite consumers (sound_manager,
 *     gui_soundmsgs) don't need to depend on the sprite/icon/lens loading code
 *     just to read a single zip entry.
 * @par Comment:
 *     None.
 * @author   KeeperFX Team
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/
#include "pre_inc.h"
#include "custom_zip.h"
#include "bflib_basics.h"
#include "bflib_fileio.h"
#include "config.h"
#include <json.h>
#include <json-dom.h>
#include "post_inc.h"

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

/*
 * Speedup zip stuff
 * We postulate only one zip file loaded at once
 */
static VALUE zip_cache_v;
static VALUE *zip_cache = &zip_cache_v;

int fastUnzLocateFile(unzFile zip, const char *szFileName, int iCaseSensitivity)
{
    //return unzLocateFile(file, szFileName, iCaseSensitivity);
    char seek_for[PATH_MAX];
    strncpy(seek_for, szFileName, PATH_MAX - 1);
    seek_for[PATH_MAX - 1] = '\0';
    make_lowercase(seek_for);
    VALUE *rec = value_dict_get(zip_cache, seek_for);
    if (rec == NULL)
        return UNZ_END_OF_LIST_OF_FILE;
    unz64_file_pos file_pos = {
            .pos_in_zip_directory = value_int64(value_array_get(rec, 0)),
            .num_of_file = value_int64(value_array_get(rec, 1))
    };
    return unzGoToFilePos64(zip, &file_pos);
}

/*
 * Construct a cache for files.
 * Also if there is no indexFile just return instead
 * */
int fastUnzConstructCache(unzFile zip)
{
    char szCurrentFileName[PATH_MAX];
    if (value_type(zip_cache) != VALUE_NULL)
    {
        ERRORLOG("Zip cache is not clear!");
    }
    value_init_dict(zip_cache);

    for (int err = unzGoToFirstFile(zip);
         err == UNZ_OK;
         err = unzGoToNextFile(zip))
    {
        if (UNZ_OK != unzGetCurrentFileInfo64(zip, NULL,
                                              szCurrentFileName, sizeof(szCurrentFileName) - 1,
                                              NULL, 0, NULL, 0)
                )
        {
            continue;
        }
        make_lowercase(szCurrentFileName);

        unz64_file_pos file_pos;
        unzGetFilePos64(zip, &file_pos);

        VALUE *rec = value_dict_add(zip_cache, szCurrentFileName);
        value_init_array(rec);
        value_init_int64(value_array_append(rec), file_pos.pos_in_zip_directory);
        value_init_int64(value_array_append(rec), file_pos.num_of_file);
    }
    return UNZ_OK;
}

int fastUnzClearCache()
{
    value_fini(zip_cache);
    return 0;
}

/* end of zip stuff */

void find_map_zips(LevelNumber lvnum, const char *mod_dir, VALUE *paths)
{
    value_init_array(paths);
    char prefix[32];
    size_t prefix_len = snprintf(prefix, sizeof(prefix), "map%05d.", lvnum);
    short group = get_level_fgroup(lvnum);
    char pattern[40];
    snprintf(pattern, sizeof(pattern), "%s*zip", prefix);
    char path[PATH_MAX];
    prepare_file_path_buf_mod(path, sizeof(path), mod_dir, group, pattern);
    struct TbFileEntry entry;
    struct TbFileFind *files = LbFileFindFirst(path, &entry);
    if (files == NULL) {
        return;
    }
    do {
        if (strncasecmp(entry.Filename, prefix, prefix_len) != 0) {
            continue;
        }
        const char *suffix = entry.Filename + prefix_len;
        size_t index = 0;
        if (strcasecmp(suffix, "zip") != 0) {
            const char *ext = strrchr(suffix, '.');
            if (ext == NULL || ext == suffix || strcasecmp(ext, ".zip") != 0) {
                continue;
            }
            index = value_array_size(paths);
        }
        prepare_file_path_buf_mod(path, sizeof(path), mod_dir, group, entry.Filename);
        if (path[0] == 0) {
            continue;
        }
        VALUE *item = value_array_insert(paths, index);
        if (item == NULL || value_init_string(item, path) != 0) {
            ERRORLOG("Cannot allocate map archive path");
            value_fini(paths);
            value_init_array(paths);
            break;
        }
    } while (LbFileFindNext(files, &entry) >= 0);
    LbFileFindEnd(files);
}

static TbBool read_current_entry(unzFile zip, const char *path, const char *entry_name, unsigned char **out_data, size_t *out_size)
{
    unz_file_info64 info;
    if (unzGetCurrentFileInfo64(zip, &info, NULL, 0, NULL, 0, NULL, 0) != UNZ_OK) {
        return false;
    }
    if (info.uncompressed_size > 32 * 1024 * 1024) {
        WARNLOG("Zip entry too large: '%s' in '%s'", entry_name, path);
        return false;
    }
    size_t size = (size_t)info.uncompressed_size;
    unsigned char *data = malloc(size);
    if (data == NULL || unzOpenCurrentFile(zip) != UNZ_OK) {
        free(data);
        return false;
    }
    int bytes = unzReadCurrentFile(zip, data, size);
    if (unzCloseCurrentFile(zip) != UNZ_OK || bytes != (int)size) {
        WARNLOG("Failed to read '%s' from '%s'", entry_name, path);
        free(data);
        return false;
    }
    *out_data = data;
    *out_size = size;
    return true;
}

TbBool read_map_zip_entry(LevelNumber lvnum, const char *entry_name, unsigned char **out_data, size_t *out_size)
{
    if (out_data == NULL || out_size == NULL || entry_name == NULL) {
        return false;
    }
    *out_data = NULL;
    *out_size = 0;
    VALUE paths;
    find_map_zips(lvnum, NULL, &paths);
    TbBool found = false;
    for (size_t i = value_array_size(&paths); i > 0 && !found; i--) {
        const char *path = value_string(value_array_get(&paths, i - 1));
        unzFile zip = unzOpen(path);
        if (zip == NULL) {
            continue;
        }
        fastUnzConstructCache(zip);
        if (fastUnzLocateFile(zip, entry_name, 0) == UNZ_OK) {
            found = read_current_entry(zip, path, entry_name, out_data, out_size);
        }
        fastUnzClearCache();
        unzClose(zip);
    }
    value_fini(&paths);
    return found;
}
