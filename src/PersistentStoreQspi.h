#pragma once

// QSPI-backed persistent store for the NervousSuperGirl (target-only).
//
// Wraps the pure framing in PersistentStore.h (host-tested) with a
// daisy::QSPIHandle backend: two 4 KiB slots inside one 64 KiB QSPI sector
// (ADR-0004). Save() erases the older/invalid slot, writes the payload,
// then commits the header last — a slot only becomes valid once its CRC
// checks out, so a power cut mid-save leaves the previous slot intact.
//
// Call from the main loop only (not the audio ISR): a 4 KiB sector erase
// takes milliseconds. Saves are debounced by the caller (the T41 firmware's
// requestSettingsSave pattern carries over).

#include "PersistentStore.h"

#include "per/qspi.h"
#include "sys/dma.h"

namespace nsg {

template <typename T>
class PersistentStoreQspi
{
public:
   /** Bind to a QSPI handle; sectorOffset is masked to a 64 KiB boundary. */
   void Init(daisy::QSPIHandle& qspi,
             uint32_t           sectorOffset = kPersistentStoreSectorOffset)
   {
      qspi_   = &qspi;
      offset_ = sectorOffset & ~0xFFFFu;
   }

   /** Load the newest valid slot into `out`.
    *  Returns false when no slot is valid (caller applies defaults);
    *  `out` is untouched in that case. */
   bool Load(T& out)
   {
      static_assert(sizeof(T) <= kPersistentStoreSlotSize
                        - PersistentStorePayloadOffset(),
                    "PersistentStore payload does not fit a slot");

      int         best    = -1;
      uint16_t    bestSeq = 0;
      for(int s = 0; s < 2; s++)
      {
         uint8_t* mapped = SlotPtr(s);
         if(PersistentStoreSlotValid(mapped,
                                     kPersistentStoreSlotSize,
                                     sizeof(T)))
         {
            PersistentStoreSlotHeader header;
            memcpy(&header, mapped, sizeof(header));
            if(best < 0 || PersistentStoreSeqAfter(header.seq, bestSeq))
            {
               best    = s;
               bestSeq = header.seq;
            }
         }
      }
      if(best < 0)
      {
         return false;
      }
      memcpy(&out,
             SlotPtr(best) + PersistentStorePayloadOffset(),
             sizeof(T));
      return true;
   }

   /** Write `in` into the older (or invalid) slot and commit it.
    *  Returns false on any QSPI error. */
   bool Save(const T& in)
   {
      static_assert(sizeof(T) <= kPersistentStoreSlotSize
                        - PersistentStorePayloadOffset(),
                    "PersistentStore payload does not fit a slot");

      // Survey both slots: validity + sequence.
      bool     valid[2];
      uint16_t seq[2] = {0, 0};
      for(int s = 0; s < 2; s++)
      {
         uint8_t* mapped = SlotPtr(s);
         valid[s] = PersistentStoreSlotValid(mapped,
                                             kPersistentStoreSlotSize,
                                             sizeof(T));
         if(valid[s])
         {
            PersistentStoreSlotHeader header;
            memcpy(&header, mapped, sizeof(header));
            seq[s] = header.seq;
         }
      }

      // Pick the write target and the new sequence number.
      int      target;
      uint16_t newSeq;
      if(!valid[0] && !valid[1])
      {
         target = 0;
         newSeq = 0;
      }
      else if(!valid[0])
      {
         target = 0;
         newSeq = static_cast<uint16_t>(seq[1] + 1);
      }
      else if(!valid[1])
      {
         target = 1;
         newSeq = static_cast<uint16_t>(seq[0] + 1);
      }
      else if(PersistentStoreSeqAfter(seq[0], seq[1]))
      {
         // Slot 0 is newer -> slot 1 is the older one.
         target = 1;
         newSeq = static_cast<uint16_t>(seq[0] + 1);
      }
      else
      {
         target = 0;
         newSeq = static_cast<uint16_t>(seq[1] + 1);
      }

      const uint32_t slotAddr = SlotAddr(target);

      // Erase, payload first, header (the commit point) last.
      if(qspi_->EraseSector(slotAddr) != daisy::QSPIHandle::Result::OK)
      {
         return false;
      }
      const uint8_t* payload
          = reinterpret_cast<const uint8_t*>(&in);
      if(qspi_->Write(slotAddr + PersistentStorePayloadOffset(),
                      sizeof(T),
                      const_cast<uint8_t*>(payload))
         != daisy::QSPIHandle::Result::OK)
      {
         return false;
      }

      PersistentStoreSlotHeader header;
      header.magic   = kPersistentStoreMagic;
      header.version = kPersistentStoreFormat;
      header.seq     = newSeq;
      header.size    = sizeof(T);
      header.crc     = PersistentStoreCrc32(&in, sizeof(T));
      if(qspi_->Write(slotAddr,
                      sizeof(header),
                      reinterpret_cast<uint8_t*>(&header))
         != daisy::QSPIHandle::Result::OK)
      {
         return false;
      }
      return true;
   }

private:
   uint32_t SlotAddr(int s) const
   {
      return offset_ + static_cast<uint32_t>(s) * kPersistentStoreSlotSize;
   }

   uint8_t* SlotPtr(int s)
   {
      uint8_t* mapped
          = static_cast<uint8_t*>(qspi_->GetData(SlotAddr(s)));
      // The D-cache can hold stale lines for memory-mapped QSPI; always
      // invalidate before reading a slot (same pattern as libDaisy's
      // PersistentStorage).
      dsy_dma_invalidate_cache_for_buffer(mapped,
                                          kPersistentStoreSlotSize);
      return mapped;
   }

   daisy::QSPIHandle* qspi_   = nullptr;
   uint32_t           offset_ = kPersistentStoreSectorOffset;
};

} // namespace nsg