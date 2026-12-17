#include "library/library_content.h"

bool library_content_fingerprint(const Library *library, uint32_t *fingerprint)
{
    *fingerprint = library->content_fingerprint;
    return library->content_known;
}
