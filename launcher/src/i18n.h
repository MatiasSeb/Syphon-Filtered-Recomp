// Idioma del launcher: español (el texto del código) o inglés (tabla en i18n.cpp).
// T("texto en español") devuelve la traducción si el idioma es inglés y existe; si no,
// el mismo texto. Sirve igual con literales y con textos de tablas (kPadButtons...).
#pragma once

#include <string>

enum class Lang { kEs, kEn };

void set_lang(Lang l);
Lang lang();

// "auto" sigue el idioma de Windows (español -> es, cualquier otro -> en).
Lang lang_from_setting(const std::string& setting);

const char* T(const char* es);

// Para tests: claves sin traducción (debería estar vacía).
int i18n_entry_count();
