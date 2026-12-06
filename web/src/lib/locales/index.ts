import { en } from "./en";
import { it } from "./it";
import { de } from "./de";
import { fr } from "./fr";
import { es } from "./es";
import { ru } from "./ru";
import { tr } from "./tr";
import { pl } from "./pl";

import type { Messages } from "./en";

export type { MessageKey, Messages } from "./en";

export const translations: Record<string, Messages> = { en, it, de, fr, es, ru, tr, pl };
