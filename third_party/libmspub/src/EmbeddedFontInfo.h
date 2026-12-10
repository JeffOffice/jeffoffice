/* -*- Mode: C++; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*- */
/*
 * This file is part of the libmspub project.
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/.
 */

#ifndef INCLUDED_EMBEDDEDFONTINFO_H
#define INCLUDED_EMBEDDEDFONTINFO_H

#include <librevenge/librevenge.h>

namespace libmspub
{
struct EmbeddedFontInfo
{
  librevenge::RVNGString m_name;
  librevenge::RVNGBinaryData m_blob;
  // JeffPub patch: the font table's entry as the file has it, around the font's block, so that a save can write it back byte for byte:
  // what comes before the block (in the entry's body), the block's own id, type, and length (6 bytes), and what follows it.
  bool m_hasFrame;
  unsigned m_entryType;
  librevenge::RVNGBinaryData m_before, m_head, m_after;
  // The size the font's record says it has (its blob is empty when that is past what is read).
  unsigned long m_declared;
  EmbeddedFontInfo(const librevenge::RVNGString &name, const librevenge::RVNGBinaryData &data) :
    m_name(name), m_blob(data), m_hasFrame(false), m_entryType(0), m_before(), m_head(), m_after(), m_declared(0)
  {
  }
};
} // namespace libmspub

#endif /* INCLUDED_EMBEDDEDFONTINFO_H */
/* vim:set shiftwidth=2 softtabstop=2 expandtab: */
