/*
 * Compatibility shim:
 * Some third-party components require a component named "json".
 * This local component aliases to Espressif's cJSON component.
 */

int json_component_alias_keep_nonempty_translation_unit;
