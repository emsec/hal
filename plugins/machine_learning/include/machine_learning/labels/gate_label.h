/**
 * @file gate_label.h
 * @brief This file contains classes and functions for labeling gates within a machine learning context.
 */

#pragma once

#include "hal_core/defines.h"
#include "hal_core/utilities/result.h"
#include "machine_learning/types.h"

#include <map>
#include <vector>

namespace hal
{
    /* Forward declarations */
    class Gate;
    class Netlist;
    enum class GateTypeProperty : int;
    enum class PinType : int;

    namespace machine_learning
    {
        namespace gate_label
        {
            /**
             * @class GateLabel
             * @brief Base class for calculating labels for machine learning models.
             *
             * This abstract class provides methods for calculating labels based on various criteria.
             */
            class GateLabel
            {
            public:
                /**
                 * @brief Calculate labels for a given gate pair.
                 * @param[in] ctx - The machine learning context.
                 * @param[in] g - The gate
                 * @returns A vector of labels on success, an error otherwise.
                 */
                virtual Result<std::vector<u32>> calculate_label(Context& ctx, const Gate* g) const = 0;

                /**
                 * @brief Calculate labels for multiple gate.
                 * @param[in] ctx - The machine learning context.
                 * @param[in] gate_pairs - The gate to label.
                 * @returns A vector of label vectors for each pair on success, an error otherwise.
                 */
                virtual Result<std::vector<std::vector<u32>>> calculate_labels(Context& ctx, const std::vector<Gate*>& gates) const = 0;

                /**
                 * @brief Calculate labels within the labeling context.
                 * @param[in] ctx - The machine learning context.
                 * @returns A labels on success, an error otherwise.
                 */
                virtual Result<std::vector<std::vector<u32>>> calculate_labels(Context& ctx) const = 0;

                virtual std::string to_string() const = 0;

                /**
                 * @brief Concise per-index description of the label vector produced by
                 *        calculate_label(ctx, ...).
                 *
                 * The returned vector's size equals the width of the label vector, and entry i
                 * is a short label describing what the value at index i represents (typically a
                 * one-hot class indicator such as "match", "mismatch", or a per-keyword class).
                 * Labels are purely descriptive (no to_string() prefix).
                 *
                 * @param[in] ctx - The machine learning context.
                 * @returns One concise descriptor per index of the label vector.
                 */
                virtual std::vector<std::string> get_legend(Context& ctx) const = 0;
            };

            /**
             * @class GateNameKeyWord
             * @brief Labels gate based on whether their name includes a keyword or not.
             */
            class GateNameKeyWord : public GateLabel
            {
            public:
                /**
                 * @brief Default constructor.
                 */
                GateNameKeyWord(const std::string& key_word, const std::vector<GateTypeProperty>& applicable_to = {}) : m_key_word(key_word), m_applicable_to(applicable_to){};

                const std::vector<u32> MATCH    = {1, 0, 0};
                const std::vector<u32> MISMATCH = {0, 1, 0};
                const std::vector<u32> NA       = {0, 0, 1};

                Result<std::vector<u32>> calculate_label(Context& ctx, const Gate* g) const override;
                Result<std::vector<std::vector<u32>>> calculate_labels(Context& ctx, const std::vector<Gate*>& gates) const override;
                Result<std::vector<std::vector<u32>>> calculate_labels(Context& ctx) const override;
                std::string to_string() const override;
                std::vector<std::string> get_legend(Context& ctx) const override;

            private:
                const std::string m_key_word;
                const std::vector<GateTypeProperty> m_applicable_to;
            };

            /**
             * @class NetNameKeyWord
             * @brief Labels gate based on whether one of the net names at specified pins includes a keyword or not.
             */
            class NetNameKeyWord : public GateLabel
            {
            public:
                /**
                 * @brief Default constructor.
                 */
                NetNameKeyWord(const std::string& key_word, const std::vector<PinType>& pin_types, const std::vector<GateTypeProperty>& applicable_to = {})
                    : m_key_word(key_word), m_pin_types(pin_types), m_applicable_to(applicable_to){};

                const std::vector<u32> MATCH    = {1, 0, 0};
                const std::vector<u32> MISMATCH = {0, 1, 0};
                const std::vector<u32> NA       = {0, 0, 1};

                Result<std::vector<u32>> calculate_label(Context& ctx, const Gate* g) const override;
                Result<std::vector<std::vector<u32>>> calculate_labels(Context& ctx, const std::vector<Gate*>& gates) const override;
                Result<std::vector<std::vector<u32>>> calculate_labels(Context& ctx) const override;
                std::string to_string() const override;
                std::vector<std::string> get_legend(Context& ctx) const override;

            private:
                const std::string m_key_word;
                const std::vector<PinType> m_pin_types;
                const std::vector<GateTypeProperty> m_applicable_to;
            };

            /**
             * @class GateNameKeyWords
             * @brief Labels gate based on which keyword of a selection it matches
             */
            class GateNameKeyWords : public GateLabel
            {
            public:
                /**
                 * @brief Default constructor.
                 */
                GateNameKeyWords(const std::vector<std::string>& key_words, const std::vector<GateTypeProperty>& applicable_to = {}, const bool allow_multiple = false)
                    : m_key_words(key_words), m_applicable_to(applicable_to), m_allow_multiple(allow_multiple), NO_MATCH(make_no_match()), NA(make_na()){};

                Result<std::vector<u32>> calculate_label(Context& ctx, const Gate* g) const override;
                Result<std::vector<std::vector<u32>>> calculate_labels(Context& ctx, const std::vector<Gate*>& gates) const override;
                Result<std::vector<std::vector<u32>>> calculate_labels(Context& ctx) const override;
                std::string to_string() const override;
                std::vector<std::string> get_legend(Context& ctx) const override;

            private:
                const std::vector<std::string> m_key_words;
                const std::vector<GateTypeProperty> m_applicable_to;
                const bool m_allow_multiple;

            public:
                const std::vector<u32> NO_MATCH;
                const std::vector<u32> NA;

            private:
                std::vector<u32> make_no_match() const
                {
                    std::vector<u32> v(m_key_words.size(), 0);

                    // If the label is appblicable to all gates than we do not need the NA label
                    if (m_applicable_to.empty())
                    {
                        v.insert(v.end(), {1});
                    }
                    else
                    {
                        v.insert(v.end(), {1, 0});
                    }

                    return v;
                }

                std::vector<u32> make_na() const
                {
                    std::vector<u32> v(m_key_words.size(), 0);
                    if (m_applicable_to.empty())
                    {
                        log_error("machine_learning", "generating a Not Applicable label for a label that is applicable to all gate types");
                        v.insert(v.end(), {0});
                    }
                    else
                    {
                        v.insert(v.end(), {0, 1});
                    }

                    return v;
                }

                Result<std::vector<u32>> make_match(const u32 i) const
                {
                    if (i >= m_key_words.size())
                    {
                        return ERR("cannot construct a match for keyword at index " + std::to_string(i) + " as there are only " + std::to_string(m_key_words.size()) + " many keywords!");
                    }

                    return make_match(std::vector<u32>{i});
                }

                Result<std::vector<u32>> make_match(const std::vector<u32>& i) const
                {
                    if (!m_allow_multiple && i.size() > 1)
                    {
                        return ERR("cannot construct a match label for " + std::to_string(i.size()) + " keywords, when the label does not allow for multiple matches!");
                    }

                    if (i.empty())
                    {
                        return ERR("cannot construct a match label without any matching keywords. Construct a no match instead.");
                    }

                    u32 label_size = m_key_words.size() + 1;
                    if (!m_applicable_to.empty())
                    {
                        // if the label is not applicable to all gate types we need to account for any possible NA labels
                        label_size += 1;
                    }

                    std::vector<u32> v(label_size, 0);
                    for (const auto ii : i)
                    {
                        if (ii >= m_key_words.size())
                        {
                            return ERR("cannot construct a match for keyword at index " + std::to_string(ii) + " as there are only " + std::to_string(m_key_words.size()) + " many keywords!");
                        }

                        v[ii] = 1;
                    }
                    return OK(v);
                }
            };

            /**
             * @class NetNameKeyWords
             * @brief Labels gate based on whether one of the net names at specified pins matches keywords of a selection or no
             */
            class NetNameKeyWords : public GateLabel
            {
            public:
                /**
                 * @brief Default constructor.
                 */
                NetNameKeyWords(const std::vector<std::string>& key_words,
                                const std::vector<PinType>& pin_types,
                                const std::vector<GateTypeProperty>& applicable_to = {},
                                const bool allow_multiple                          = false)
                    : m_key_words(key_words), m_pin_types(pin_types), m_applicable_to(applicable_to), m_allow_multiple(allow_multiple), NO_MATCH(make_no_match()), NA(make_na()){};

                Result<std::vector<u32>> calculate_label(Context& ctx, const Gate* g) const override;
                Result<std::vector<std::vector<u32>>> calculate_labels(Context& ctx, const std::vector<Gate*>& gates) const override;
                Result<std::vector<std::vector<u32>>> calculate_labels(Context& ctx) const override;
                std::string to_string() const override;
                std::vector<std::string> get_legend(Context& ctx) const override;

            private:
                const std::vector<std::string> m_key_words;
                const std::vector<PinType> m_pin_types;
                const std::vector<GateTypeProperty> m_applicable_to;
                const bool m_allow_multiple;

            public:
                const std::vector<u32> NO_MATCH;
                const std::vector<u32> NA;

            private:
                std::vector<u32> make_no_match() const
                {
                    std::vector<u32> v(m_key_words.size(), 0);

                    // If the label is appblicable to all gates than we do not need the NA label
                    if (m_applicable_to.empty())
                    {
                        v.insert(v.end(), {1});
                    }
                    else
                    {
                        v.insert(v.end(), {1, 0});
                    }

                    return v;
                }

                std::vector<u32> make_na() const
                {
                    std::vector<u32> v(m_key_words.size(), 0);
                    if (m_applicable_to.empty())
                    {
                        log_error("machine_learning", "generating a Not Applicable label for a label that is applicable to all gate types");
                        v.insert(v.end(), {0});
                    }
                    else
                    {
                        v.insert(v.end(), {0, 1});
                    }

                    return v;
                }

                Result<std::vector<u32>> make_match(const u32 i) const
                {
                    if (i >= m_key_words.size())
                    {
                        return ERR("cannot construct a match for keyword at index " + std::to_string(i) + " as there are only " + std::to_string(m_key_words.size()) + " many keywords!");
                    }

                    return make_match(std::vector<u32>{i});
                }

                Result<std::vector<u32>> make_match(const std::vector<u32>& i) const
                {
                    if (!m_allow_multiple && i.size() > 1)
                    {
                        return ERR("cannot construct a match label for " + std::to_string(i.size()) + " keywords, when the label does not allow for multiple matches!");
                    }

                    if (i.empty())
                    {
                        return ERR("cannot construct a match label without any matching keywords. Construct a no match instead.");
                    }

                    u32 label_size = m_key_words.size() + 1;
                    if (!m_applicable_to.empty())
                    {
                        // if the label is not applicable to all gate types we need to account for any possible NA labels
                        label_size += 1;
                    }

                    std::vector<u32> v(label_size, 0);
                    for (const auto ii : i)
                    {
                        if (ii >= m_key_words.size())
                        {
                            return ERR("cannot construct a match for keyword at index " + std::to_string(ii) + " as there are only " + std::to_string(m_key_words.size()) + " many keywords!");
                        }

                        v[ii] = 1;
                    }
                    return OK(v);
                }
            };

            /**
             * @class ModuleNameKeyWords
             * @brief Labels gate based on which keyword of its parent module(s) name is matching
             */
            class ModuleNameKeyWords : public GateLabel
            {
            public:
                /**
                 * @brief Default constructor.
                 */
                ModuleNameKeyWords(const std::vector<std::string>& key_words, const std::vector<GateTypeProperty>& applicable_to = {}, const bool recursive = false, const bool allow_multiple = false)
                    : m_key_words(wrap(key_words)), m_applicable_to(applicable_to), m_recursive(recursive), m_allow_multiple(allow_multiple), NO_MATCH(make_no_match()), NA(make_na()){};

                ModuleNameKeyWords(const std::vector<std::vector<std::string>>& key_words,
                                   const std::vector<GateTypeProperty>& applicable_to = {},
                                   const bool recursive                               = false,
                                   const bool allow_multiple                          = false)
                    : m_key_words(key_words), m_applicable_to(applicable_to), m_recursive(recursive), m_allow_multiple(allow_multiple), NO_MATCH(make_no_match()), NA(make_na()){};

                Result<std::vector<u32>> calculate_label(Context& ctx, const Gate* g) const override;
                Result<std::vector<std::vector<u32>>> calculate_labels(Context& ctx, const std::vector<Gate*>& gates) const override;
                Result<std::vector<std::vector<u32>>> calculate_labels(Context& ctx) const override;
                std::string to_string() const override;
                std::vector<std::string> get_legend(Context& ctx) const override;

            private:
                const std::vector<std::vector<std::string>> m_key_words;
                const std::vector<GateTypeProperty> m_applicable_to;
                const bool m_recursive;
                const bool m_allow_multiple;

            public:
                const std::vector<u32> NO_MATCH;
                const std::vector<u32> NA;

            private:
                static std::vector<std::vector<std::string>> wrap(const std::vector<std::string>& v)
                {
                    std::vector<std::vector<std::string>> result;
                    result.reserve(v.size());
                    for (const auto& s : v)
                    {
                        result.push_back({s});
                    }
                    return result;
                }

                std::vector<u32> make_no_match() const
                {
                    std::vector<u32> v(m_key_words.size(), 0);

                    // If the label is appblicable to all gates than we do not need the NA label
                    if (m_applicable_to.empty())
                    {
                        v.insert(v.end(), {1});
                    }
                    else
                    {
                        v.insert(v.end(), {1, 0});
                    }

                    return v;
                }

                std::vector<u32> make_na() const
                {
                    std::vector<u32> v(m_key_words.size(), 0);
                    if (m_applicable_to.empty())
                    {
                        log_error("machine_learning", "generating a Not Applicable label for a label that is applicable to all gate types");
                        v.insert(v.end(), {0});
                    }
                    else
                    {
                        v.insert(v.end(), {0, 1});
                    }

                    return v;
                }

                Result<std::vector<u32>> make_match(const u32 i) const
                {
                    if (i >= m_key_words.size())
                    {
                        return ERR("cannot construct a match for keyword at index " + std::to_string(i) + " as there are only " + std::to_string(m_key_words.size()) + " many keywords!");
                    }

                    return make_match(std::vector<u32>{i});
                }

                Result<std::vector<u32>> make_match(const std::vector<u32>& i) const
                {
                    if (!m_allow_multiple && i.size() > 1)
                    {
                        return ERR("cannot construct a match label for " + std::to_string(i.size()) + " keywords, when the label does not allow for multiple matches!");
                    }

                    if (i.empty())
                    {
                        return ERR("cannot construct a match label without any matching keywords. Construct a no match instead.");
                    }

                    u32 label_size = m_key_words.size() + 1;
                    if (!m_applicable_to.empty())
                    {
                        // if the label is not applicable to all gate types we need to account for any possible NA labels
                        label_size += 1;
                    }

                    std::vector<u32> v(label_size, 0);
                    for (const auto ii : i)
                    {
                        if (ii >= m_key_words.size())
                        {
                            return ERR("cannot construct a match for keyword at index " + std::to_string(ii) + " as there are only " + std::to_string(m_key_words.size()) + " many keywords!");
                        }

                        v[ii] = 1;
                    }
                    return OK(v);
                }
            };

            /**
             * @class StateFlipFlop
             * @brief Labels flip-flop gates based on whether they belong to a control FSM state register.
             *
             * Annotations must be loaded first via annotate_from_netlist_metadata(), which reads the
             * "FSM_state_registers" list from the design metadata and marks every FF gate whose
             * reconstructed multi-bit word name contains one of those register names.
             */
            class StateFlipFlop : public GateLabel
            {
            public:
                StateFlipFlop() = default;

                const std::vector<u32> MATCH    = {1, 0, 0};
                const std::vector<u32> MISMATCH = {0, 1, 0};
                const std::vector<u32> NA       = {0, 0, 1};

                Result<std::vector<u32>> calculate_label(Context& ctx, const Gate* g) const override;
                Result<std::vector<std::vector<u32>>> calculate_labels(Context& ctx, const std::vector<Gate*>& gates) const override;
                Result<std::vector<std::vector<u32>>> calculate_labels(Context& ctx) const override;
                std::string to_string() const override;
                std::vector<std::string> get_legend(Context& ctx) const override;

                /**
                 * @brief Read FSM state register names from the design metadata file and annotate
                 *        each FF gate whose multi-bit word matches a register name.
                 *
                 * Expects the JSON path: design_information.FSM_state_registers (array of strings).
                 * The annotation is written to every matching gate's data container under the
                 * category "StateFlipFlop", key "is_state_ff".
                 *
                 * @param[in] ctx           - The machine learning context (provides multi-bit information).
                 * @param[in] nl            - The netlist whose gates are to be annotated.
                 * @param[in] metadata_path - Path to the JSON metadata file.
                 * @returns The number of annotated gates on success, an error otherwise.
                 */
                Result<u32> annotate_from_netlist_metadata(Context& ctx, Netlist* nl, const std::string& metadata_path) const;
            };

            /**
             * @class GroupMembership
             * @brief Labels flip-flop gates based on membership in named design groups.
             *
             * Takes a list of lists of group name keys. Each inner list is looked up in the
             * design_information section of the metadata JSON. Non-FF gates receive the
             * not_applicable label (last dimension). FF gates that match none of the groups receive
             * the no_match label (second-to-last dimension).
             *
             * Example: group_names = [["group_a", "group_b"], ["group_c"]] produces a
             * 4-dimensional label vector [group_a_or_b, group_c, no_match, not_applicable].
             * A gate in group_a → [1, 0, 0, 0].
             *
             * Annotations must be loaded first via annotate_from_netlist_metadata().
             */
            class GroupMembership : public GateLabel
            {
            public:
                /**
                 * @param[in] group_names - List of lists of group name keys to look up in
                 *                          design_information. Each inner list merges into one
                 *                          label dimension; the union of their registers is used.
                 */
                explicit GroupMembership(std::vector<std::vector<std::string>> group_names);

                Result<std::vector<u32>> calculate_label(Context& ctx, const Gate* g) const override;
                Result<std::vector<std::vector<u32>>> calculate_labels(Context& ctx, const std::vector<Gate*>& gates) const override;
                Result<std::vector<std::vector<u32>>> calculate_labels(Context& ctx) const override;
                std::string to_string() const override;
                std::vector<std::string> get_legend(Context& ctx) const override;

                /**
                 * @brief Read group register names from the design metadata file and annotate
                 *        each FF gate whose multi-bit word matches a register in any group.
                 *
                 * For every group name key, expects design_information.<key> to be an array of
                 * register name strings. A matching gate is annotated in its data container under
                 * category "GroupMembership", key = "<dim_index>" (the 0-based index of the outer
                 * list entry that contains the matching group name).
                 *
                 * @param[in] ctx           - The machine learning context (provides multi-bit information).
                 * @param[in] nl            - The netlist whose gates are to be annotated.
                 * @param[in] metadata_path - Path to the JSON metadata file.
                 * @returns The number of annotated gates on success, an error otherwise.
                 */
                Result<u32> annotate_from_netlist_metadata(Context& ctx, Netlist* nl, const std::string& metadata_path) const;

            private:
                std::vector<std::vector<std::string>> m_group_names;
                std::string m_category;
            };

        }    // namespace gate_label
    }    // namespace machine_learning
}    // namespace hal