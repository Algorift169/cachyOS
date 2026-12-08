#include "auth_validate.h"

#include "lib/string.h"

bool auth_validate_username(const char *username)
{
    if (username == NULL || username[0] == '\0')
    {
        return false;
    }

    size_t username_length = strlen(username);

    if (username_length < 2U || username_length > 31U)
    {
        return false;
    }

    for (size_t index = 0U; index < username_length; index++)
    {
        char character = username[index];
        bool valid_letter = character >= 'a' && character <= 'z';
        bool valid_upper = character >= 'A' && character <= 'Z';
        bool valid_digit = character >= '0' && character <= '9';
        bool valid_symbol = character == '_' || character == '-' || character == '.';

        if (!valid_letter && !valid_upper && !valid_digit && !valid_symbol)
        {
            return false;
        }
    }

    return true;
}

bool auth_validate_password(const char *password)
{
    if (password == NULL)
    {
        return false;
    }

    return strlen(password) <= 128U;
}

bool auth_validate_uid_text(const char *text, uint32_t *uid)
{
    if (text == NULL || strlen(text) != 3U || uid == NULL)
    {
        return false;
    }

    if (text[0] < '0' || text[0] > '9' || text[1] < '0' || text[1] > '9' || text[2] < '0' ||
        text[2] > '9')
    {
        return false;
    }

    uint32_t parsed_uid = ((uint32_t)(text[0] - '0') * 100U) + ((uint32_t)(text[1] - '0') * 10U) +
                          (uint32_t)(text[2] - '0');

    if (parsed_uid == 0U)
    {
        return false;
    }

    *uid = parsed_uid;
    return auth_validate_uid(parsed_uid);
}

bool auth_validate_uid(uint32_t uid)
{
    return uid >= 1U && uid <= 199U;
}
