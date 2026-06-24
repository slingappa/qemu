/*
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * RISC-V RPMI Clock service.
 *
 * Copyright (c) 2026 Qualcomm Technologies, Inc.
 * Author:
 *  Subrahmanya Lingappa <subrahmanya.lingappa@oss.qualcomm.com>
 */

#include "qemu/osdep.h"
#include "riscv_rpmi_internal.h"

static const uint64_t riscv_rpmi_clock_rate_linear[] = {
    0x1111111122222222ULL, 0xbbbbbbbbccccccccULL, 0x2222222222222222ULL,
};

static const uint64_t riscv_rpmi_clock_rate_discrete[] = {
    0x1111111122222222ULL, 0x2222222233333333ULL,
    0x3333333344444444ULL, 0x4444444455555555ULL,
    0x5555555566666666ULL, 0x6666666677777777ULL,
};

static const struct rpmi_clock_data riscv_rpmi_clock_data[] = {
    {
        .name = "clock0",
        .parent_id = -1U,
        .transition_latency_ms = 100,
        .rate_count = ARRAY_SIZE(riscv_rpmi_clock_rate_linear),
        .clock_type = RPMI_CLK_TYPE_LINEAR,
        .clock_rate_array = riscv_rpmi_clock_rate_linear,
    }, {
        .name = "clock1",
        .parent_id = 0,
        .transition_latency_ms = 100,
        .rate_count = ARRAY_SIZE(riscv_rpmi_clock_rate_linear),
        .clock_type = RPMI_CLK_TYPE_LINEAR,
        .clock_rate_array = riscv_rpmi_clock_rate_linear,
    }, {
        .name = "clock2",
        .parent_id = 0,
        .transition_latency_ms = 50,
        .rate_count = ARRAY_SIZE(riscv_rpmi_clock_rate_discrete),
        .clock_type = RPMI_CLK_TYPE_DISCRETE,
        .clock_rate_array = riscv_rpmi_clock_rate_discrete,
    }, {
        .name = "clock3",
        .parent_id = 1,
        .transition_latency_ms = 50,
        .rate_count = ARRAY_SIZE(riscv_rpmi_clock_rate_discrete),
        .clock_type = RPMI_CLK_TYPE_DISCRETE,
        .clock_rate_array = riscv_rpmi_clock_rate_discrete,
    }, {
        .name = "clock4",
        .parent_id = 1,
        .transition_latency_ms = 100,
        .rate_count = ARRAY_SIZE(riscv_rpmi_clock_rate_linear),
        .clock_type = RPMI_CLK_TYPE_LINEAR,
        .clock_rate_array = riscv_rpmi_clock_rate_linear,
    }, {
        .name = "clock5",
        .parent_id = 4,
        .transition_latency_ms = 50,
        .rate_count = ARRAY_SIZE(riscv_rpmi_clock_rate_discrete),
        .clock_type = RPMI_CLK_TYPE_DISCRETE,
        .clock_rate_array = riscv_rpmi_clock_rate_discrete,
    },
};

static const RiscvRpmiClockState riscv_rpmi_clock_reset_state[] = {
    [0] = { RPMI_CLK_STATE_ENABLED, 0x1111111122222222ULL },
    [1] = { RPMI_CLK_STATE_ENABLED, 0xbbbbbbbbccccccccULL },
    [2] = { RPMI_CLK_STATE_ENABLED, 0x2222222233333333ULL },
    [3] = { RPMI_CLK_STATE_ENABLED, 0x3333333344444444ULL },
    [4] = { RPMI_CLK_STATE_ENABLED, 0x1111111122222222ULL },
    [5] = { RPMI_CLK_STATE_ENABLED, 0x5555555566666666ULL },
};

static enum rpmi_error riscv_rpmi_clock_pick_discrete_rate(
    const struct rpmi_clock_data *data, enum rpmi_clock_rate_match match,
    uint64_t rate, uint64_t *new_rate)
{
    const uint64_t *rates = data->clock_rate_array;
    uint64_t candidate = 0;
    bool found = false;

    for (uint32_t i = 0; i < data->rate_count; i++) {
        if (match == RPMI_CLK_RATE_MATCH_ROUND_DOWN && rates[i] <= rate) {
            candidate = rates[i];
            found = true;
        } else if (match == RPMI_CLK_RATE_MATCH_ROUND_UP &&
                   rates[i] >= rate) {
            candidate = rates[i];
            found = true;
            break;
        } else if (match == RPMI_CLK_RATE_MATCH_PLATFORM) {
            if (!found ||
                (rates[i] > rate ? rates[i] - rate : rate - rates[i]) <
                (candidate > rate ? candidate - rate : rate - candidate)) {
                candidate = rates[i];
                found = true;
            }
        }
    }

    if (!found) {
        return RPMI_ERR_INVALID_PARAM;
    }

    *new_rate = candidate;
    return RPMI_SUCCESS;
}

static enum rpmi_error riscv_rpmi_clock_pick_linear_rate(
    const struct rpmi_clock_data *data, enum rpmi_clock_rate_match match,
    uint64_t rate, uint64_t *new_rate)
{
    const uint64_t min = data->clock_rate_array[0];
    const uint64_t max = data->clock_rate_array[1];
    const uint64_t step = data->clock_rate_array[2];
    uint64_t lower;
    uint64_t upper;

    if (!step || min > max || (max - min) % step) {
        return RPMI_ERR_INVALID_PARAM;
    }

    if (rate < min) {
        if (match == RPMI_CLK_RATE_MATCH_ROUND_DOWN) {
            return RPMI_ERR_INVALID_PARAM;
        }
        *new_rate = min;
        return RPMI_SUCCESS;
    }
    if (rate > max) {
        if (match == RPMI_CLK_RATE_MATCH_ROUND_UP) {
            return RPMI_ERR_INVALID_PARAM;
        }
        *new_rate = max;
        return RPMI_SUCCESS;
    }

    lower = min + ((rate - min) / step) * step;
    if (lower == rate || match == RPMI_CLK_RATE_MATCH_ROUND_DOWN) {
        *new_rate = lower;
        return RPMI_SUCCESS;
    }

    upper = lower + step;
    if (match == RPMI_CLK_RATE_MATCH_ROUND_UP) {
        *new_rate = upper;
    } else if (rate - lower <= upper - rate) {
        *new_rate = lower;
    } else {
        *new_rate = upper;
    }
    return RPMI_SUCCESS;
}

static enum rpmi_error riscv_rpmi_clock_pick_rate(
    uint32_t clock_id, enum rpmi_clock_rate_match match, uint64_t rate,
    uint64_t *new_rate)
{
    const struct rpmi_clock_data *data = &riscv_rpmi_clock_data[clock_id];

    if (match >= RPMI_CLK_RATE_MATCH_MAX) {
        return RPMI_ERR_INVALID_PARAM;
    }

    if (data->clock_type == RPMI_CLK_TYPE_DISCRETE) {
        return riscv_rpmi_clock_pick_discrete_rate(data, match, rate,
                                                   new_rate);
    }
    if (data->clock_type == RPMI_CLK_TYPE_LINEAR && data->rate_count == 3) {
        return riscv_rpmi_clock_pick_linear_rate(data, match, rate,
                                                 new_rate);
    }

    return RPMI_ERR_INVALID_PARAM;
}

static enum rpmi_error riscv_rpmi_clock_set_state(
    void *priv, uint32_t clock_id, enum rpmi_clock_state state)
{
    RiscvRpmiState *s = priv;

    if (clock_id >= RISCV_RPMI_CLOCK_COUNT || !s->clock_state ||
        state >= RPMI_CLK_STATE_MAX) {
        return RPMI_ERR_INVALID_PARAM;
    }

    s->clock_state[clock_id].state = state;
    return RPMI_SUCCESS;
}

static enum rpmi_error riscv_rpmi_clock_get_state_rate(
    void *priv, uint32_t clock_id, enum rpmi_clock_state *state,
    uint64_t *rate)
{
    RiscvRpmiState *s = priv;

    if (clock_id >= RISCV_RPMI_CLOCK_COUNT || !s->clock_state ||
        (!state && !rate)) {
        return RPMI_ERR_INVALID_PARAM;
    }

    if (state) {
        *state = s->clock_state[clock_id].state;
    }
    if (rate) {
        *rate = s->clock_state[clock_id].rate;
    }

    return RPMI_SUCCESS;
}

static rpmi_bool_t riscv_rpmi_clock_rate_change_match(void *priv,
                                                      uint32_t clock_id,
                                                      uint64_t rate)
{
    RiscvRpmiState *s = priv;
    uint64_t current_rate;

    if (clock_id >= RISCV_RPMI_CLOCK_COUNT || !s->clock_state) {
        return false;
    }

    current_rate = s->clock_state[clock_id].rate;
    if (rate > current_rate && rate - current_rate > 0x100) {
        return true;
    }
    if (rate < current_rate && current_rate - rate > 0x100) {
        return true;
    }

    return false;
}

static enum rpmi_error riscv_rpmi_clock_set_rate(
    void *priv, uint32_t clock_id, enum rpmi_clock_rate_match match,
    uint64_t rate, uint64_t *new_rate)
{
    RiscvRpmiState *s = priv;
    enum rpmi_error ret;

    if (clock_id >= RISCV_RPMI_CLOCK_COUNT || !s->clock_state ||
        !new_rate) {
        return RPMI_ERR_INVALID_PARAM;
    }

    if (!riscv_rpmi_clock_rate_change_match(priv, clock_id, rate)) {
        return RPMI_ERR_ALREADY;
    }

    ret = riscv_rpmi_clock_pick_rate(clock_id, match, rate, new_rate);
    if (ret) {
        return ret;
    }

    s->clock_state[clock_id].rate = *new_rate;
    return RPMI_SUCCESS;
}

static enum rpmi_error riscv_rpmi_clock_set_rate_recalc(
    void *priv, uint32_t clock_id, uint64_t parent_rate, uint64_t *new_rate)
{
    RiscvRpmiState *s = priv;
    uint32_t parent_id;
    uint64_t old_parent_rate;
    uint64_t low;
    uint64_t high;
    uint64_t rate;
    enum rpmi_error ret;

    if (clock_id >= RISCV_RPMI_CLOCK_COUNT || !s->clock_state ||
        !parent_rate || !new_rate) {
        return RPMI_ERR_INVALID_PARAM;
    }

    parent_id = riscv_rpmi_clock_data[clock_id].parent_id;
    old_parent_rate = s->clock_state[clock_id].parent_rate;
    if (parent_id >= RISCV_RPMI_CLOCK_COUNT || !old_parent_rate) {
        return RPMI_ERR_INVALID_PARAM;
    }

    mulu64(&low, &high, s->clock_state[clock_id].rate, parent_rate);
    divu128(&low, &high, old_parent_rate);
    rate = high ? (parent_rate > old_parent_rate ? UINT64_MAX : 0) : low;

    ret = riscv_rpmi_clock_pick_rate(clock_id,
                                     RPMI_CLK_RATE_MATCH_PLATFORM,
                                     rate, new_rate);
    if (ret) {
        return ret;
    }

    s->clock_state[clock_id].rate = *new_rate;
    s->clock_state[clock_id].parent_rate = parent_rate;
    return RPMI_SUCCESS;
}

static const struct rpmi_clock_platform_ops riscv_rpmi_clock_ops = {
    .set_state = riscv_rpmi_clock_set_state,
    .get_state_and_rate = riscv_rpmi_clock_get_state_rate,
    .rate_change_match = riscv_rpmi_clock_rate_change_match,
    .set_rate = riscv_rpmi_clock_set_rate,
    .set_rate_recalc = riscv_rpmi_clock_set_rate_recalc,
};

static bool riscv_rpmi_clock_create(RiscvRpmiState *s,
                                    struct rpmi_service_group **group,
                                    Error **errp)
{
    s->clock_state = g_memdup2(riscv_rpmi_clock_reset_state,
                               sizeof(riscv_rpmi_clock_reset_state));
    for (uint32_t i = 0; i < RISCV_RPMI_CLOCK_COUNT; i++) {
        uint32_t parent_id = riscv_rpmi_clock_data[i].parent_id;

        if (parent_id < RISCV_RPMI_CLOCK_COUNT) {
            s->clock_state[i].parent_rate = s->clock_state[parent_id].rate;
        }
    }
    *group = rpmi_service_group_clock_create(
        ARRAY_SIZE(riscv_rpmi_clock_data), riscv_rpmi_clock_data,
        &riscv_rpmi_clock_ops, s);
    if (!*group) {
        g_clear_pointer(&s->clock_state, g_free);
        error_setg(errp, "failed to create RPMI clock service group");
        return false;
    }

    return true;
}

static void riscv_rpmi_clock_destroy(RiscvRpmiState *s)
{
    if (s->clock_group) {
        rpmi_service_group_clock_destroy(s->clock_group);
        s->clock_group = NULL;
    }

    g_clear_pointer(&s->clock_state, g_free);
}

bool riscv_rpmi_clock_add(RiscvRpmiState *s, Error **errp)
{
    struct rpmi_service_group *group;

    if (s->clock_group) {
        error_setg(errp, "duplicate RPMI clock service descriptor");
        return false;
    }

    if (!riscv_rpmi_clock_create(s, &group, errp)) {
        return false;
    }

    if (!riscv_rpmi_context_add_group(s, group, "clock", errp)) {
        s->clock_group = group;
        riscv_rpmi_clock_destroy(s);
        return false;
    }

    s->clock_group = group;
    return true;
}

void riscv_rpmi_clock_remove(RiscvRpmiState *s)
{
    riscv_rpmi_context_remove_group(s, s->clock_group);
    riscv_rpmi_clock_destroy(s);
}
