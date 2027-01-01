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

static VALUE zip_cache;
static VALUE map_zip_paths;
static VALUE map_zip_indexes;
static LevelNumber cached_level;

static int seek_zip_entry(unzFile zip, const VALUE *record)
{
    unz64_file_pos pos = {
        .pos_in_zip_directory = value_int64(value_array_get(record, 0)),
        .num_of_file = value_int64(value_array_get(record, 1))
    };
    return unzGoToFilePos64(zip, &pos);
}

int fastUnzLocateFile(unzFile zip, const char *szFileName, int iCaseSensitivity)
{
    char key[PATH_MAX];
    snprintf(key, sizeof(key), "%s", szFileName);
    make_lowercase(key);
    VALUE *record = value_dict_get(&zip_cache, key);
    if (record == NULL) {
        return UNZ_END_OF_LIST_OF_FILE;
    }
    return seek_zip_entry(zip, record);
}

static int build_zip_index(unzFile zip, VALUE *index)
{
    if (value_init_dict(index) != 0) {
        return UNZ_INTERNALERROR;
    }
    for (int err = unzGoToFirstFile(zip); err == UNZ_OK; err = unzGoToNextFile(zip)) {
        char name[PATH_MAX];
        unz64_file_pos pos;
        if (unzGetCurrentFileInfo64(zip, NULL, name, sizeof(name), NULL, 0, NULL, 0) != UNZ_OK ||
            unzGetFilePos64(zip, &pos) != UNZ_OK) {
            continue;
        }
        name[sizeof(name) - 1] = '\0';
        make_lowercase(name);
        VALUE *record = value_dict_add(index, name);
        if (record == NULL) {
            continue;
        }
        value_init_array(record);
        value_init_int64(value_array_append(record), pos.pos_in_zip_directory);
        value_init_int64(value_array_append(record), pos.num_of_file);
    }
    return UNZ_OK;
}

int fastUnzConstructCache(unzFile zip)
{
    if (value_type(&zip_cache) != VALUE_NULL) {
        ERRORLOG("Zip cache is not clear!");
        value_fini(&zip_cache);
    }
    return build_zip_index(zip, &zip_cache);
}

int fastUnzClearCache(void)
{
    value_fini(&zip_cache);
    return 0;
}

void clear_map_zip_cache(void)
{
    value_fini(&map_zip_paths);
    value_fini(&map_zip_indexes);
}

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
    if (value_type(&map_zip_paths) != VALUE_ARRAY || cached_level != lvnum) {
        clear_map_zip_cache();
        cached_level = lvnum;
        find_map_zips(lvnum, NULL, &map_zip_paths);
        value_init_dict(&map_zip_indexes);
    }
    char key[PATH_MAX];
    snprintf(key, sizeof(key), "%s", entry_name);
    make_lowercase(key);
    for (size_t i = value_array_size(&map_zip_paths); i > 0; i--) {
        const char *path = value_string(value_array_get(&map_zip_paths, i - 1));
        VALUE *index = value_dict_get_or_add(&map_zip_indexes, path);
        if (index == NULL) {
            continue;
        }
        if (value_type(index) == VALUE_DICT && value_dict_get(index, key) == NULL) {
            continue;
        }
        unzFile zip = unzOpen(path);
        if (zip == NULL) {
            continue;
        }
        if (value_type(index) == VALUE_NULL && build_zip_index(zip, index) != UNZ_OK) {
            unzClose(zip);
            continue;
        }
        VALUE *record = value_dict_get(index, key);
        TbBool found = record != NULL && seek_zip_entry(zip, record) == UNZ_OK &&
            read_current_entry(zip, path, entry_name, out_data, out_size);
        unzClose(zip);
        if (found) {
            return true;
        }
    }
    return false;
}
