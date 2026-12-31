#pragma once

// Pure, host-testable framing for the NervousSuperGirl persistent store.
//
// Backend: one 64 KiB sector of QSPI flash at a fixed offset (ADR-0004),
// split into two 4 KiB slots. Saves alternate between the slots; each slot
// carries a header with magic, format version, sequence number, payload size
// and CRC32, so a partially written or corrupt slot is rejected on load and
// the other slot (or factory defaults) wins. Power-cut safe: at most one
// slot is being written at any time, and a slot is only valid once its CRC
// checks out.
//
// This header has NO target dependencies (no libDaisy/Arduino includes) so
// the framing stays host-testable (`pio test -e native`). The QSPI-backed
// wrapper lives in PersistentStoreQspi.h.

#include <stdint.h>
#include <string.h>

namespace nsg {

/** Container identity. Bump on any layout change. */
constexpr uint32_t kPersistentStoreMagic   = 0x4E534731u; // "NSG1"
constexpr uint16_t kPersistentStoreFormat  = 1;

/** Sector assignments (ADR-0004): one 64 KiB sector per blob, all
 *  64 KiB-aligned, beyond the bootloader's reserved first four sectors
 *  (0x000000-0x3FFFF) and the program image (starts at 0x40000, capped at
 *  480 kB by BOOT_SRAM). */
constexpr uint32_t kSettingsSectorOffset  = 0x00100000u; // AppSettings
constexpr uint32_t kControlMapSectorOffset = 0x00110000u; // ControlMap

/** Default sector (AppSettings). */
constexpr uint32_t kPersistentStoreSectorOffset = kSettingsSectorOffset;

/** Each slot gets a whole 4 KiB QSPI sector (the erase granularity). */
constexpr uint32_t kPersistentStoreSlotSize = 4096u;

/** Slot header: 16 bytes, naturally aligned (no packing needed). */
struct PersistentStoreSlotHeader
{
   uint32_t magic;   // kPersistentStoreMagic
   uint16_t version; // kPersistentStoreFormat
   uint16_t seq;     // write counter (wraps; only the ordering matters)
   uint32_t size;    // payload bytes that follow the header
   uint32_t crc;     // CRC32 of the payload
};

/** Payload offset inside a slot. */
constexpr uint32_t PersistentStorePayloadOffset()
{
   return static_cast<uint32_t>(sizeof(PersistentStoreSlotHeader));
}

/** CRC32 (ISO-HDLC: poly 0xEDB88320, init and final inversion) — the
 *  classic Ethernet CRC-32. Bitwise (no table): payloads are tiny. */
inline uint32_t PersistentStoreCrc32(const void* data, uint32_t len)
{
   const uint8_t* p = static_cast<const uint8_t*>(data);
   uint32_t       crc = 0xFFFFFFFFu;
   while(len--)
   {
      crc ^= *p++;
      for(int bit = 0; bit < 8; bit++)
      {
         crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
      }
   }
   return ~crc;
}

/** True if `a` is newer than `b` under uint16 wraparound. */
inline bool PersistentStoreSeqAfter(uint16_t a, uint16_t b)
{
   return static_cast<uint16_t>(a - b) < 0x8000u;
}

/** Fill a slot buffer (slotSize bytes) with header + payload.
 *  The rest of the slot is left as-is (erased 0xFF in practice). */
inline void PersistentStoreWriteSlot(uint8_t*       slotBytes,
                                     uint32_t       slotSize,
                                     uint16_t       seq,
                                     const void*    payload,
                                     uint32_t       payloadSize)
{
   PersistentStoreSlotHeader header;
   header.magic   = kPersistentStoreMagic;
   header.version = kPersistentStoreFormat;
   header.seq     = seq;
   header.size    = payloadSize;
   header.crc     = PersistentStoreCrc32(payload, payloadSize);

   memcpy(slotBytes, &header, sizeof(header));
   memcpy(slotBytes + PersistentStorePayloadOffset(), payload, payloadSize);
   // Anything between payload end and slotSize is untouched (erased).
   (void)slotSize;
}

/** Validate a slot buffer: magic, format version, size and CRC32 must all
 *  agree with the expected payload size. */
inline bool PersistentStoreSlotValid(const uint8_t* slotBytes,
                                     uint32_t       slotSize,
                                     uint32_t       payloadSize)
{
   if(slotSize < PersistentStorePayloadOffset() + payloadSize)
   {
      return false;
   }
   PersistentStoreSlotHeader header;
   memcpy(&header, slotBytes, sizeof(header));
   if(header.magic != kPersistentStoreMagic)
   {
      return false;
   }
   if(header.version != kPersistentStoreFormat)
   {
      return false;
   }
   if(header.size != payloadSize)
   {
      return false;
   }
   uint32_t crc
       = PersistentStoreCrc32(slotBytes + PersistentStorePayloadOffset(),
                              header.size);
   return crc == header.crc;
}

} // namespace nsg