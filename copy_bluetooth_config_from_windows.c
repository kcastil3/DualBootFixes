#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <hivex.h>
#include <glib.h>

/*
 * Remove colons from a MAC address in place.
 */
void remove_colons(char *str)
{
    char *read = str;
    char *write = str;

    while (*read != '\0')
    {
        if (*read != ':')
            *write++ = *read;

        read++;
    }

    *write = '\0';
}

/*
 * Convert a Windows MAC address to BlueZ format.
 *
 * aabbccddeeff -> AA:BB:CC:DD:EE:FF
 */
int format_mac(const char *source, char destination[18])
{
    if (strlen(source) != 12)
        return -1;

    for (size_t i = 0; i < 12; i++)
    {
        if (!g_ascii_isxdigit(source[i]))
            return -1;
    }

    int j = 0;

    for (int i = 0; i < 12; i++)
    {
        if (i != 0 && i % 2 == 0)
            destination[j++] = ':';

        destination[j++] = g_ascii_toupper(source[i]);
    }

    destination[j] = '\0';

    return 0;
}

/*
 * Convert raw bytes into a hexadecimal string.
 *
 * Destination must contain at least (length * 2) + 1 bytes.
 */
void bytes_to_hex(
    const unsigned char *data,
    size_t length,
    char *destination)
{
    for (size_t i = 0; i < length; i++)
    {
        snprintf(
            destination + (i * 2),
            3,
            "%02X",
            (unsigned int)data[i]
        );
    }

    destination[length * 2] = '\0';
}

/*
 * Determine the active Windows control set.
 */
int get_control_set(hive_h *hive, char destination[14])
{
    hive_node_h root = hivex_root(hive);

    if (root == 0)
        return -1;

    hive_node_h select =
        hivex_node_get_child(hive, root, "Select");

    if (select == 0)
        return -1;

    hive_value_h current =
        hivex_node_get_value(hive, select, "Current");

    if (current == 0)
        return -1;

    int32_t control_set = hivex_value_dword(hive, current);

    if (control_set <= 0 || control_set > 999)
        return -1;

    snprintf(
        destination,
        14,
        "ControlSet%03d",
        (int)control_set
    );

    return 0;
}

/*
 * Traverse a Windows registry path.
 */
hive_node_h get_registry_node(
    hive_h *hive,
    const char *path[])
{
    hive_node_h node = hivex_root(hive);

    if (node == 0)
        return 0;

    for (size_t i = 0; path[i] != NULL; i++)
    {
        node = hivex_node_get_child(
            hive,
            node,
            path[i]
        );

        if (node == 0)
        {
            fprintf(stderr,
                    "Registry node not found: %s\n",
                    path[i]);

            return 0;
        }
    }

    return node;
}

/*
 * Update an existing BlueZ Bluetooth Classic link key.
 */
int update_bluez_link_key(
    const char *controller,
    const char *device,
    const unsigned char *data,
    size_t length)
{
    if (length != 16)
    {
        fprintf(stderr, "Invalid link key length\n");
        return -1;
    }

    char controller_mac[18];
    char device_mac[18];

    if (format_mac(controller, controller_mac) != 0 ||
        format_mac(device, device_mac) != 0)
    {
        fprintf(stderr, "Invalid MAC address\n");
        return -1;
    }

    char hex_key[33];

    bytes_to_hex(data, length, hex_key);

    char path[256];

    snprintf(
        path,
        sizeof(path),
        "/var/lib/bluetooth/%s/%s/info",
        controller_mac,
        device_mac
    );

    GKeyFile *key_file = g_key_file_new();
    GError *error = NULL;

    // Open existing BlueZ configuration
    if (!g_key_file_load_from_file(
            key_file,
            path,
            G_KEY_FILE_KEEP_COMMENTS |
            G_KEY_FILE_KEEP_TRANSLATIONS,
            &error))
    {
        fprintf(stderr,
                "Cannot open %s: %s\n",
                path,
                error->message);

        g_error_free(error);
        g_key_file_free(key_file);

        return -1;
    }

    // Verify that the device already has a link key
    if (!g_key_file_has_key(
            key_file,
            "LinkKey",
            "Key",
            NULL))
    {
        fprintf(stderr,
                "No existing LinkKey for %s\n",
                device_mac);

        g_key_file_free(key_file);

        return -1;
    }

    // Replace the Linux pairing key
    g_key_file_set_string(
        key_file,
        "LinkKey",
        "Key",
        hex_key
    );

    // Serialize updated configuration
    gsize config_length;

    gchar *config_data = g_key_file_to_data(
        key_file,
        &config_length,
        NULL
    );

    // Atomically replace existing configuration
    gboolean success = g_file_set_contents_full(
        path,
        config_data,
        config_length,
        G_FILE_SET_CONTENTS_CONSISTENT |
        G_FILE_SET_CONTENTS_DURABLE,
        0600,
        &error
    );

    if (!success)
    {
        fprintf(stderr,
                "Cannot update %s: %s\n",
                device_mac,
                error->message);

        g_error_free(error);
    }
    else
    {
        printf("Updated link key: %s\n", device_mac);
    }

    g_free(config_data);
    g_key_file_free(key_file);

    return success ? 0 : -1;
}

int main(int argc, char *argv[])
{
    // Retrieve controller address from command-line argument
    if (argc != 2)
    {
        fprintf(stderr,
                "Usage: %s <controller MAC address>\n",
                argv[0]);

        return 1;
    }

    char bluetooth_controller[18];

    if (strlen(argv[1]) >= sizeof(bluetooth_controller))
    {
        fprintf(stderr, "Invalid controller MAC address\n");
        return 1;
    }

    strcpy(bluetooth_controller, argv[1]);

    remove_colons(bluetooth_controller);

    char formatted_controller[18];

    if (format_mac(
            bluetooth_controller,
            formatted_controller) != 0)
    {
        fprintf(stderr, "Invalid controller MAC address\n");
        return 1;
    }

    printf("Linux controller: %s\n", formatted_controller);

    // Open Windows SYSTEM hive in read-only mode
    const char *windows_path =
        "/mnt/windows/Windows/System32/config/SYSTEM";

    hive_h *hive = hivex_open(windows_path, 0);

    if (hive == NULL)
    {
        perror("hivex_open");
        return 1;
    }

    // Determine active Windows control set
    char control_set[14];

    if (get_control_set(hive, control_set) != 0)
    {
        fprintf(stderr,
                "Cannot determine active control set\n");

        hivex_close(hive);

        return 1;
    }

    printf("Windows control set: %s\n", control_set);

    // Navigate to the Bluetooth registry node
    const char *hivex_path[] = {
        control_set,
        "Services",
        "BTHPORT",
        "Parameters",
        "Keys",
        NULL
    };

    hive_node_h node =
        get_registry_node(hive, hivex_path);

    if (node == 0)
    {
        hivex_close(hive);
        return 1;
    }

    // Find matching Bluetooth adapter
    hive_node_h adapter =
        hivex_node_get_child(
            hive,
            node,
            bluetooth_controller
        );

    if (adapter == 0)
    {
        fprintf(stderr,
                "Matching Windows Bluetooth adapter not found\n");

        hivex_close(hive);

        return 1;
    }

    printf("Matching Windows adapter found\n");

    // Retrieve registry values from the matched adapter
    hive_value_h *values =
        hivex_node_values(hive, adapter);

    if (values == NULL)
    {
        perror("hivex_node_values");
        hivex_close(hive);

        return 1;
    }

    size_t updated = 0;
    size_t skipped = 0;
    size_t failed = 0;

    // Enumerate paired Bluetooth Classic devices
    for (size_t i = 0; values[i] != 0; i++)
    {
        char *value_name =
            hivex_value_key(hive, values[i]);

        if (value_name == NULL)
        {
            perror("hivex_value_key");
            failed++;
            continue;
        }

        hive_type type;
        size_t length;

        char *data = hivex_value_value(
            hive,
            values[i],
            &type,
            &length
        );

        if (data == NULL)
        {
            perror("hivex_value_value");

            failed++;
            free(value_name);

            continue;
        }

        printf("\nDevice: %s\n", value_name);
        printf("Type: %d\n", (int)type);
        printf("Length: %zu bytes\n", length);

        // Registry type 3 is REG_BINARY
        if (type == 3 && length == 16)
        {
            if (update_bluez_link_key(
                    bluetooth_controller,
                    value_name,
                    (const unsigned char *)data,
                    length) == 0)
            {
                updated++;
            }
            else
            {
                failed++;
            }
        }
        else
        {
            printf("Skipping unsupported registry value\n");
            skipped++;
        }

        free(data);
        free(value_name);
    }

    free(values);
    hivex_close(hive);

    printf("\nSynchronization complete\n");
    printf("Updated: %zu\n", updated);
    printf("Skipped: %zu\n", skipped);
    printf("Failed:  %zu\n", failed);

    return failed == 0 ? 0 : 1;
}
