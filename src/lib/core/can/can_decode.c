#include "lib/can_decode.h"

#define FRAME_BITS 64u

static uint64_t low_mask(uint32_t length)
{
    return (length >= 64u) ? UINT64_MAX : ((UINT64_C(1) << length) - 1u);
}

/* Motorola start bit (DBC numbering) -> index counted from the MSB of byte 0. */
static uint32_t motorola_msb_index(uint32_t start_bit)
{
    return (start_bit / 8u) * 8u + (7u - (start_bit % 8u));
}

/* Is the signal inside 64 bits? Gives the number of payload bytes it needs. */
static bool layout(const can_signal_def_t *def, uint32_t *bytes_needed)
{
    uint32_t end;

    if (def->length == 0u || def->length > FRAME_BITS || def->start_bit >= FRAME_BITS) {
        return false;
    }
    if (def->byte_order == CAN_BYTE_ORDER_INTEL) {
        end = (uint32_t)def->start_bit + def->length; /* LSB-first index, exclusive */
    } else {
        end = motorola_msb_index(def->start_bit) + def->length; /* MSB-first index, exclusive */
    }
    if (end > FRAME_BITS) {
        return false;
    }
    *bytes_needed = (end + 7u) / 8u;
    return true;
}

static uint64_t load_le(const uint8_t data[8])
{
    uint64_t v = 0;

    for (uint32_t i = 0; i < 8u; i++) {
        v |= (uint64_t)data[i] << (8u * i);
    }
    return v;
}

static uint64_t load_be(const uint8_t data[8])
{
    uint64_t v = 0;

    for (uint32_t i = 0; i < 8u; i++) {
        v = (v << 8) | data[i];
    }
    return v;
}

static void store_le(uint8_t data[8], uint64_t v)
{
    for (uint32_t i = 0; i < 8u; i++) {
        data[i] = (uint8_t)(v >> (8u * i));
    }
}

static void store_be(uint8_t data[8], uint64_t v)
{
    for (uint32_t i = 0; i < 8u; i++) {
        data[i] = (uint8_t)(v >> (56u - 8u * i));
    }
}

/* Shift that moves the signal's LSB to bit 0 of the loaded word. */
static uint32_t word_shift(const can_signal_def_t *def)
{
    if (def->byte_order == CAN_BYTE_ORDER_INTEL) {
        return def->start_bit;
    }
    return FRAME_BITS - (motorola_msb_index(def->start_bit) + def->length);
}

status_t can_signal_raw(const can_signal_def_t *def, const can_frame_t *frame, uint64_t *raw)
{
    uint32_t bytes_needed;
    uint64_t word;

    if (def == NULL || frame == NULL || raw == NULL || !layout(def, &bytes_needed) ||
        frame->dlc < bytes_needed) {
        return STATUS_INVALID_ARG;
    }
    word = (def->byte_order == CAN_BYTE_ORDER_INTEL) ? load_le(frame->data)
                                                     : load_be(frame->data);
    *raw = (word >> word_shift(def)) & low_mask(def->length);
    return STATUS_OK;
}

status_t can_signal_decode(const can_signal_def_t *def, const can_frame_t *frame, float *value)
{
    uint64_t raw;
    double   number;
    status_t st;

    if (value == NULL) {
        return STATUS_INVALID_ARG;
    }
    st = can_signal_raw(def, frame, &raw);
    if (st != STATUS_OK) {
        return st;
    }
    if (def->has_invalid && raw == def->invalid_raw) {
        return STATUS_NOT_READY;
    }

    if (def->is_signed && def->length < 64u && (raw >> (def->length - 1u)) != 0u) {
        raw |= ~low_mask(def->length); /* sign-extend */
    }
    number = def->is_signed ? (double)(int64_t)raw : (double)raw;
    *value = (float)(number * (double)def->scale + (double)def->offset);
    return STATUS_OK;
}

status_t can_signal_encode(const can_signal_def_t *def, float value, can_frame_t *frame)
{
    uint32_t bytes_needed;
    uint32_t shift;
    uint64_t mask;
    uint64_t word;
    uint64_t raw;
    double   scaled;
    double   lo;
    double   hi;

    if (def == NULL || frame == NULL || def->scale == 0.0f || !layout(def, &bytes_needed)) {
        return STATUS_INVALID_ARG;
    }

    if (def->length >= 64u) {
        lo = def->is_signed ? -9.2e18 : 0.0;
        hi = def->is_signed ? 9.2e18 : 1.8e19;
    } else if (def->is_signed) {
        lo = -(double)(UINT64_C(1) << (def->length - 1u));
        hi = (double)((UINT64_C(1) << (def->length - 1u)) - 1u);
    } else {
        lo = 0.0;
        hi = (double)low_mask(def->length);
    }
    scaled = ((double)value - (double)def->offset) / (double)def->scale;
    scaled = (scaled >= 0.0) ? scaled + 0.5 : scaled - 0.5; /* round half away from zero */
    if (scaled < lo) {
        scaled = lo;
    }
    if (scaled > hi) {
        scaled = hi;
    }
    raw = def->is_signed ? (uint64_t)(int64_t)scaled : (uint64_t)scaled;

    mask = low_mask(def->length);
    shift = word_shift(def);
    if (def->byte_order == CAN_BYTE_ORDER_INTEL) {
        word = load_le(frame->data);
        word = (word & ~(mask << shift)) | ((raw & mask) << shift);
        store_le(frame->data, word);
    } else {
        word = load_be(frame->data);
        word = (word & ~(mask << shift)) | ((raw & mask) << shift);
        store_be(frame->data, word);
    }
    if (frame->dlc < bytes_needed) {
        frame->dlc = (uint8_t)bytes_needed;
    }
    return STATUS_OK;
}

size_t can_decode_frame(const vehicle_def_t *vehicle, const can_frame_t *frame)
{
    size_t updated = 0;

    if (vehicle == NULL || frame == NULL || frame->rtr) {
        return 0;
    }
    for (size_t i = 0; i < vehicle->signal_count; i++) {
        const can_signal_def_t *def = &vehicle->signals[i];
        float                   value;
        status_t                st;

        if (def->id != frame->id || def->extended != frame->extended) {
            continue;
        }
        st = can_signal_decode(def, frame, &value);
        if (st == STATUS_OK) {
            vehicle_data_set(def->signal, value, def->timeout_ms);
            updated++;
        } else if (st == STATUS_NOT_READY) {
            vehicle_data_invalidate(def->signal);
            updated++;
        }
        /* STATUS_INVALID_ARG: frame shorter than the table says; ignore it. */
    }
    return updated;
}

/* Payload bits a signal occupies, as a set of DBC bit numbers (byte * 8 + bit). */
static uint64_t occupied_bits(const can_signal_def_t *def)
{
    uint64_t bits = 0;
    uint32_t pos = def->start_bit;

    if (def->byte_order == CAN_BYTE_ORDER_INTEL) {
        return low_mask(def->length) << def->start_bit;
    }
    for (uint32_t i = 0; i < def->length; i++) {
        bits |= UINT64_C(1) << pos;
        pos = ((pos % 8u) == 0u) ? pos + 15u : pos - 1u; /* next lower bit, Motorola order */
    }
    return bits;
}

status_t can_decode_check(const vehicle_def_t *vehicle, size_t *bad_index)
{
    if (vehicle == NULL || (vehicle->signals == NULL && vehicle->signal_count != 0u)) {
        return STATUS_INVALID_ARG;
    }
    for (size_t i = 0; i < vehicle->signal_count; i++) {
        const can_signal_def_t *def = &vehicle->signals[i];
        uint32_t                bytes_needed;
        bool                    ok;

        ok = (unsigned)def->signal < (unsigned)VEHICLE_SIGNAL_COUNT && def->scale != 0.0f &&
             layout(def, &bytes_needed) &&
             (def->extended ? def->id <= 0x1FFFFFFFu : def->id <= 0x7FFu);
        for (size_t j = 0; ok && j < i; j++) {
            const can_signal_def_t *other = &vehicle->signals[j];

            if (other->id == def->id && other->extended == def->extended &&
                (occupied_bits(other) & occupied_bits(def)) != 0u) {
                ok = false;
            }
        }
        if (!ok) {
            if (bad_index != NULL) {
                *bad_index = i;
            }
            return STATUS_INVALID_ARG;
        }
    }
    return STATUS_OK;
}
