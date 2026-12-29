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

struct MapZipList find_map_zips(LevelNumber lvnum, const char *mod_dir)
{
    struct MapZipList zips = {0};
    char prefix[32];
    size_t prefix_len = snprintf(prefix, sizeof(prefix), "map%05d.", lvnum);
    short group = get_level_fgroup(lvnum);
    const char *pattern = prepare_file_fmtpath_mod(mod_dir, group, "%s*zip", prefix);
    struct TbFileEntry entry;
    struct TbFileFind *files = LbFileFindFirst(pattern, &entry);
    if (files == NULL) {
        return zips;
    }
    do {
        const char *name = entry.Filename;
        if (strncasecmp(name, prefix, prefix_len) != 0) {
            continue;
        }
        const char *suffix = name + prefix_len;
        const char *extension = strrchr(suffix, '.');
        TbBool legacy = strcasecmp(suffix, "zip") == 0;
        if (!legacy && (extension == NULL || extension == suffix || strcasecmp(extension, ".zip") != 0)) {
            continue;
        }
        char path[PATH_MAX];
        prepare_file_path_buf_mod(path, sizeof(path), mod_dir, group, name);
        if (path[0] == '\0') {
            continue;
        }
        char **paths = realloc(zips.paths, (zips.count + 1) * sizeof(*paths));
        if (paths == NULL) {
            ERRORLOG("Cannot allocate map archive list");
            break;
        }
        zips.paths = paths;
        char *copy = strdup(path);
        if (copy == NULL) {
            ERRORLOG("Cannot allocate map archive path");
            break;
        }
        size_t index = zips.count;
        if (legacy) {
            memmove(paths + 1, paths, zips.count * sizeof(*paths));
            index = 0;
        }
        paths[index] = copy;
        zips.count++;
    } while (LbFileFindNext(files, &entry) >= 0);
    LbFileFindEnd(files);
    return zips;
}

void free_map_zips(struct MapZipList *zips)
{
    for (size_t i = 0; i < zips->count; i++) {
        free(zips->paths[i]);
    }
    free(zips->paths);
}

static TbBool read_zip_entry(const char *fname, const char *entry_name, unsigned char **out_data, size_t *out_size)
{
    unzFile zip = unzOpen(fname);
    if (zip == NULL)
    {
        return false;
    }

    TbBool ok = false;
    if (UNZ_OK == fastUnzConstructCache(zip))
    {
        if (UNZ_OK == fastUnzLocateFile(zip, entry_name, 0))
        {
            unz_file_info64 zip_info = {0};
            if (UNZ_OK == unzGetCurrentFileInfo64(zip, &zip_info, NULL, 0, NULL, 0, NULL, 0))
            {
                if (zip_info.uncompressed_size > 32 * 1024 * 1024)
                {
                    WARNLOG("Zip entry too large: '%s' in '%s'", entry_name, fname);
                }
                else
                {
                    unsigned char *data = malloc((size_t)zip_info.uncompressed_size);
                    if (data != NULL)
                    {
                        if (UNZ_OK == unzOpenCurrentFile(zip))
                        {
                            if (unzReadCurrentFile(zip, data, zip_info.uncompressed_size) == (int)zip_info.uncompressed_size)
                            {
                                *out_data = data;
                                *out_size = (size_t)zip_info.uncompressed_size;
                                ok = true;
                            }
                            else
                            {
                                WARNLOG("Failed to read '%s' from '%s'", entry_name, fname);
                                free(data);
                            }
                            unzCloseCurrentFile(zip);
                        }
                        else
                        {
                            free(data);
                        }
                    }
                }
            }
        }
        fastUnzClearCache();
    }
    unzClose(zip);
    return ok;
}

TbBool read_map_zip_entry(LevelNumber lvnum, const char *entry_name, unsigned char **out_data, size_t *out_size)
{
    if (out_data == NULL || out_size == NULL || entry_name == NULL) {
        return false;
    }
    *out_data = NULL;
    *out_size = 0;
    struct MapZipList zips = find_map_zips(lvnum, NULL);
    TbBool found = false;
    for (size_t i = zips.count; i > 0 && !found; i--) {
        found = read_zip_entry(zips.paths[i - 1], entry_name, out_data, out_size);
    }
    free_map_zips(&zips);
    return found;
}
