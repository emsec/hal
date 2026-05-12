#include "hal_core/defines.h"
#include "hal_core/netlist/gate.h"
#include "hal_core/netlist/net.h"
#include "machine_learning/features/gate_feature.h"

#include <unordered_set>
#include <vector>

namespace hal
{
    namespace machine_learning
    {
        namespace gate_feature
        {
            Result<std::vector<FEATURE_TYPE>> BooleanInfluence::calculate_feature(Context& ctx, const Gate* g) const
            {
                // Only meaningful for sequential gates.
                if (!g->get_type()->has_property(GateTypeProperty::sequential))
                {
                    return OK(std::vector<FEATURE_TYPE>(m_moments.size(), FEATURE_TYPE(0)));
                }

                // 1. Get the output nets of the gate.
                std::vector<Net*> output_nets;
                for (const auto* ep : g->get_fan_out_endpoints())
                {
                    if (ep->get_pin() == nullptr)
                    {
                        continue;
                    }
                    // if (std::find(m_forbidden_pin_types.begin(), m_forbidden_pin_types.end(), ep->get_pin()->get_type()) != m_forbidden_pin_types.end())
                    // {
                    //     continue;
                    // }
                    Net* net = ep->get_net();
                    if (net != nullptr)
                    {
                        output_nets.push_back(net);
                    }
                }

                if (output_nets.empty())
                {
                    return OK(std::vector<FEATURE_TYPE>(m_moments.size(), FEATURE_TYPE(0)));
                }

                // 2. Find all the nets whose Boolean function is influenced by the gate's output nets, and get their Boolean functions.
                const auto sequential_influenced_nets_res = ctx.get_sequential_influenced_nets();
                if (sequential_influenced_nets_res.is_error())
                {
                    return ERR_APPEND(sequential_influenced_nets_res.get_error(),
                                      "unable to calculate Boolean influence for gate " + g->get_name() + " with ID " + std::to_string(g->get_id())
                                          + ": failed to get sequential influenced nets from context.");
                }
                const auto* sequential_influenced_nets = sequential_influenced_nets_res.get();

                // The influenced-nets index now includes target nets whose Boolean function was
                // skipped because its input set exceeded m_max_boolean_function_input_size. Those
                // nets have no entry in the Boolean-influence cache, so we filter them out here.
                const auto input_count_res = ctx.get_sequential_subgraph_function_input_count();
                if (input_count_res.is_error())
                {
                    return ERR_APPEND(input_count_res.get_error(),
                                      "unable to calculate Boolean influence for gate " + g->get_name() + " with ID " + std::to_string(g->get_id())
                                          + ": failed to get sequential subgraph function input counts from context.");
                }
                const auto* input_count_cache = input_count_res.get();
                const u32 max_input_size      = ctx.get_max_boolean_function_input_size();

                // Build (influenced_net, output_net) pairs so each lookup is scoped to the
                // output net that actually reaches the influenced net.
                std::vector<std::pair<Net*, Net*>> influenced_net_output_net_pairs;
                for (const auto& output_net : output_nets)
                {
                    const auto influenced_nets_res = sequential_influenced_nets->find(output_net);
                    if (influenced_nets_res == sequential_influenced_nets->end())
                    {
                        continue;
                    }

                    for (Net* influenced_net : influenced_nets_res->second)
                    {
                        // Skip target nets whose subgraph exceeded the input-size limit; their
                        // Boolean influence was never computed.
                        if (max_input_size > 0)
                        {
                            const auto count_it = input_count_cache->find(influenced_net);
                            if (count_it == input_count_cache->end() || count_it->second > max_input_size)
                            {
                                continue;
                            }
                        }
                        influenced_net_output_net_pairs.emplace_back(influenced_net, output_net);
                    }
                }

                if (influenced_net_output_net_pairs.empty())
                {
                    return OK(std::vector<FEATURE_TYPE>(m_moments.size(), FEATURE_TYPE(0)));
                }

                // 3. Collect all influences for the influenced nets, and calculate the requested statistical moments.
                const auto sequential_boolean_influence_res = ctx.get_sequential_boolean_influences();
                if (sequential_boolean_influence_res.is_error())
                {
                    return ERR_APPEND(sequential_boolean_influence_res.get_error(),
                                      "unable to calculate Boolean influence for gate " + g->get_name() + " with ID " + std::to_string(g->get_id())
                                          + ": failed to get sequential Boolean influence from context.");
                }
                const auto* sequential_boolean_influences = sequential_boolean_influence_res.get();

                std::vector<double> influences;
                for (const auto& [influenced_net, output_net] : influenced_net_output_net_pairs)
                {
                    const auto it = sequential_boolean_influences->find(influenced_net);
                    if (it == sequential_boolean_influences->end())
                    {
                        return ERR("unable to calculate Boolean influence for gate " + g->get_name() + " with ID " + std::to_string(g->get_id())
                                   + ": failed to find Boolean influence for influenced net " + influenced_net->get_name() + " with ID " + std::to_string(influenced_net->get_id()) + " in cache.");
                    }

                    const auto net_influence = it->second.find(output_net);
                    if (net_influence == it->second.end())
                    {
                        // Currently we determine whether a net influences another net based on the existence of a path in the netlist.
                        // This does not necessarily mean, that the net cannot be simplified out of the influenced net's Boolean function, which would lead to a missing entry in the Boolean influence cache.
                        // In that case, we treat the influence as 0 instead of erroring out.
                        influences.push_back(0.0);
                    }
                    else
                    {
                        influences.push_back(net_influence->second);
                    }
                }

                // 4. Calculate the requested statistical moments from the collected influences.
                std::vector<FEATURE_TYPE> result;
                for (const auto& moment : m_moments)
                {
                    const auto moment_result = calculate_statistical_moment(moment, std::vector<FEATURE_TYPE>(influences.begin(), influences.end()));
                    if (moment_result.is_error())
                    {
                        return ERR_APPEND(moment_result.get_error(),
                                          "unable to calculate Boolean influence for gate " + g->get_name() + " with ID " + std::to_string(g->get_id()) + ": failed to calculate statistical moment "
                                              + enum_to_string(moment) + " from influences.");
                    }
                    result.push_back(moment_result.get());
                }

                return OK(result);
            }

            std::string BooleanInfluence::to_string() const
            {
                std::string moments_str = utils::join("_", m_moments.begin(), m_moments.end(), [](const StatisticalMoment& moment) { return enum_to_string(moment); });
                return "BooleanInfluence_" + (moments_str.empty() ? "None" : moments_str);
            }

            std::vector<std::string> BooleanInfluence::get_legend(Context& ctx) const
            {
                UNUSED(ctx);
                std::vector<std::string> legend;
                legend.reserve(m_moments.size());
                for (const auto& moment : m_moments)
                {
                    legend.push_back("boolean_influence_" + enum_to_string(moment));
                }
                return legend;
            }

            namespace
            {
                // Collect the set of distinct oversized target nets the gate's output nets feed into.
                // Returns std::nullopt without an error when the feature is structurally inapplicable
                // (non-sequential gate, no output nets, no input-size limit configured) — callers
                // should then emit 0.
                Result<std::optional<std::unordered_set<const Net*>>> collect_oversized_influenced_targets(Context& ctx, const Gate* g)
                {
                    if (!g->get_type()->has_property(GateTypeProperty::sequential))
                    {
                        return OK(std::optional<std::unordered_set<const Net*>>(std::nullopt));
                    }

                    const u32 max_input_size = ctx.get_max_boolean_function_input_size();
                    if (max_input_size == 0)
                    {
                        return OK(std::optional<std::unordered_set<const Net*>>(std::nullopt));
                    }

                    std::vector<Net*> output_nets;
                    for (const auto* ep : g->get_fan_out_endpoints())
                    {
                        if (ep->get_pin() == nullptr)
                        {
                            continue;
                        }
                        if (Net* net = ep->get_net(); net != nullptr)
                        {
                            output_nets.push_back(net);
                        }
                    }
                    if (output_nets.empty())
                    {
                        return OK(std::optional<std::unordered_set<const Net*>>(std::nullopt));
                    }

                    const auto influenced_nets_res = ctx.get_sequential_influenced_nets();
                    if (influenced_nets_res.is_error())
                    {
                        return ERR_APPEND(influenced_nets_res.get_error(),
                                          "unable to collect oversized influenced targets for gate " + g->get_name() + " with ID " + std::to_string(g->get_id())
                                              + ": failed to get sequential influenced nets from context.");
                    }
                    const auto* influenced_nets = influenced_nets_res.get();

                    const auto input_count_res = ctx.get_sequential_subgraph_function_input_count();
                    if (input_count_res.is_error())
                    {
                        return ERR_APPEND(input_count_res.get_error(),
                                          "unable to collect oversized influenced targets for gate " + g->get_name() + " with ID " + std::to_string(g->get_id())
                                              + ": failed to get sequential subgraph function input counts from context.");
                    }
                    const auto* input_count_cache = input_count_res.get();

                    std::unordered_set<const Net*> oversized_targets;
                    for (const Net* output_net : output_nets)
                    {
                        const auto it = influenced_nets->find(output_net);
                        if (it == influenced_nets->end())
                        {
                            continue;
                        }
                        for (const Net* target_net : it->second)
                        {
                            const auto count_it = input_count_cache->find(target_net);
                            if (count_it == input_count_cache->end())
                            {
                                continue;
                            }
                            if (count_it->second > max_input_size)
                            {
                                oversized_targets.insert(target_net);
                            }
                        }
                    }

                    return OK(std::optional<std::unordered_set<const Net*>>(std::move(oversized_targets)));
                }
            }    // namespace

            Result<std::vector<FEATURE_TYPE>> InfluencesOversizedBooleanFunction::calculate_feature(Context& ctx, const Gate* g) const
            {
                auto res = collect_oversized_influenced_targets(ctx, g);
                if (res.is_error())
                {
                    return ERR_APPEND(res.get_error(), "unable to calculate InfluencesOversizedBooleanFunction for gate " + g->get_name() + " with ID " + std::to_string(g->get_id()) + ".");
                }
                const auto& targets = res.get();
                if (!targets.has_value() || targets->empty())
                {
                    return OK(std::vector<FEATURE_TYPE>{FEATURE_TYPE(0)});
                }
                return OK(std::vector<FEATURE_TYPE>{FEATURE_TYPE(1)});
            }

            std::string InfluencesOversizedBooleanFunction::to_string() const
            {
                return "InfluencesOversizedBooleanFunction";
            }

            std::vector<std::string> InfluencesOversizedBooleanFunction::get_legend(Context& ctx) const
            {
                UNUSED(ctx);
                return {"influences_oversized_boolean_function"};
            }

            Result<std::vector<FEATURE_TYPE>> OversizedBooleanFunctionInfluenceCount::calculate_feature(Context& ctx, const Gate* g) const
            {
                auto res = collect_oversized_influenced_targets(ctx, g);
                if (res.is_error())
                {
                    return ERR_APPEND(res.get_error(), "unable to calculate OversizedBooleanFunctionInfluenceCount for gate " + g->get_name() + " with ID " + std::to_string(g->get_id()) + ".");
                }
                const auto& targets = res.get();
                if (!targets.has_value())
                {
                    return OK(std::vector<FEATURE_TYPE>{FEATURE_TYPE(0)});
                }
                return OK(std::vector<FEATURE_TYPE>{static_cast<FEATURE_TYPE>(targets->size())});
            }

            std::string OversizedBooleanFunctionInfluenceCount::to_string() const
            {
                return "OversizedBooleanFunctionInfluenceCount";
            }

            std::vector<std::string> OversizedBooleanFunctionInfluenceCount::get_legend(Context& ctx) const
            {
                UNUSED(ctx);
                return {"oversized_boolean_function_influence_count"};
            }

        }    // namespace gate_feature
    }    // namespace machine_learning
}    // namespace hal
