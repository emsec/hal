#include "graph_algorithm/netlist_graph.h"
#include "hal_core/netlist/gate.h"
#include "hal_core/netlist/net.h"
#include "hal_core/netlist/netlist.h"
#include "netlist_test_utils.h"

#include "gtest/gtest.h"

#include <algorithm>

namespace hal
{
    using graph_algorithm::NetlistGraph;

    class NetlistGraphTest : public ::testing::Test
    {
    protected:
        std::unique_ptr<Netlist> m_nl;
        Gate* m_buf = nullptr;
        Gate* m_inv = nullptr;
        Gate* m_and = nullptr;

        /**
         * The global input net 'in' drives the buffer, the buffer drives the inverter and the AND gate, the inverter
         * drives the AND gate, and the AND gate drives the global output net 'out'.
         */
        virtual void SetUp()
        {
            test_utils::init_log_channels();

            m_nl = test_utils::create_empty_netlist();
            ASSERT_NE(m_nl, nullptr);
            const GateLibrary* gl = m_nl->get_gate_library();

            m_buf = m_nl->create_gate(gl->get_gate_type_by_name("BUF"), "buf");
            m_inv = m_nl->create_gate(gl->get_gate_type_by_name("INV"), "inv");
            m_and = m_nl->create_gate(gl->get_gate_type_by_name("AND2"), "and2");

            test_utils::connect_global_in(m_nl.get(), m_buf, "I", "in");
            test_utils::connect(m_nl.get(), m_buf, "O", m_inv, "I");
            test_utils::connect(m_nl.get(), m_buf, "O", m_and, "I0");
            test_utils::connect(m_nl.get(), m_inv, "O", m_and, "I1");
            test_utils::connect_global_out(m_nl.get(), m_and, "O", "out");
        }

        virtual void TearDown()
        {
        }

        /**
         * The edges between the gates of the netlist built by `SetUp`.
         */
        std::vector<std::pair<Gate*, Gate*>> gate_edges() const
        {
            return {{m_buf, m_inv}, {m_buf, m_and}, {m_inv, m_and}};
        }

        /**
         * Translate edges between gates into edges between the vertices of the gates in `graph`.
         */
        static std::vector<std::pair<u32, u32>> to_vertex_edges(const NetlistGraph& graph, const std::vector<std::pair<Gate*, Gate*>>& edges)
        {
            std::vector<std::pair<u32, u32>> res;
            for (const auto& [src, dst] : edges)
            {
                const auto src_vertex = graph.get_vertex_from_gate(src);
                const auto dst_vertex = graph.get_vertex_from_gate(dst);
                EXPECT_TRUE(src_vertex.is_ok());
                EXPECT_TRUE(dst_vertex.is_ok());
                if (src_vertex.is_ok() && dst_vertex.is_ok())
                {
                    res.push_back({src_vertex.get(), dst_vertex.get()});
                }
            }
            return res;
        }

        template<typename T>
        static std::vector<T> sorted(std::vector<T> v)
        {
            std::sort(v.begin(), v.end());
            return v;
        }
    };

    /**
     * A graph built from the netlist holds one edge per pair of source and destination gate of a net. get_edges returns
     * them as vertex pairs and get_edges_in_netlist as gate pairs, also when called more than once.
     *
     * Functions: from_netlist, get_edges, get_edges_in_netlist
     */
    TEST_F(NetlistGraphTest, check_get_edges)
    {
        TEST_START
        {
            auto res = NetlistGraph::from_netlist(m_nl.get());
            ASSERT_TRUE(res.is_ok());
            const std::unique_ptr<NetlistGraph> graph = res.get();

            EXPECT_EQ(graph->get_num_vertices(), 3u);
            EXPECT_EQ(graph->get_num_edges(), 3u);

            const auto expected_vertex_edges = sorted(to_vertex_edges(*graph, gate_edges()));
            for (u32 i = 0; i < 2; i++)
            {
                const auto edges = graph->get_edges();
                ASSERT_TRUE(edges.is_ok());
                EXPECT_EQ(sorted(edges.get()), expected_vertex_edges);

                const auto netlist_edges = graph->get_edges_in_netlist();
                ASSERT_TRUE(netlist_edges.is_ok());
                EXPECT_EQ(sorted(netlist_edges.get()), sorted(gate_edges()));
            }
        }
        TEST_END
    }

    /**
     * Each of the three add_edges overloads adds the given edges to a graph without edges, so that get_edges and
     * get_edges_in_netlist return them afterwards. An edge at a vertex that does not exist is rejected and leaves the
     * graph unchanged.
     *
     * Functions: from_netlist_no_edges, add_edges, get_edges, get_edges_in_netlist
     */
    TEST_F(NetlistGraphTest, check_add_edges)
    {
        TEST_START
        {
            const auto create_empty_graph = [this]() {
                auto res = NetlistGraph::from_netlist_no_edges(m_nl.get());
                EXPECT_TRUE(res.is_ok());
                std::unique_ptr<NetlistGraph> graph = res.get();
                EXPECT_EQ(graph->get_num_vertices(), 3u);
                EXPECT_EQ(graph->get_num_edges(), 0u);
                return graph;
            };

            const auto check_edges = [this](const NetlistGraph& graph) {
                EXPECT_EQ(graph.get_num_edges(), 3u);

                const auto edges = graph.get_edges();
                ASSERT_TRUE(edges.is_ok());
                EXPECT_EQ(sorted(edges.get()), sorted(to_vertex_edges(graph, gate_edges())));

                const auto netlist_edges = graph.get_edges_in_netlist();
                ASSERT_TRUE(netlist_edges.is_ok());
                EXPECT_EQ(sorted(netlist_edges.get()), sorted(gate_edges()));
            };

            // pairs of gates
            {
                const auto graph = create_empty_graph();
                ASSERT_TRUE(graph->add_edges(gate_edges()).is_ok());
                check_edges(*graph);
            }

            // pairs of vertices
            {
                const auto graph = create_empty_graph();
                ASSERT_TRUE(graph->add_edges(to_vertex_edges(*graph, gate_edges())).is_ok());
                check_edges(*graph);

                const u32 missing_vertex = graph->get_num_vertices();
                EXPECT_TRUE(graph->add_edges(std::vector<std::pair<u32, u32>>{{0, missing_vertex}}).is_error());
                check_edges(*graph);
            }

            // map from source gate to destination gates
            {
                const auto graph = create_empty_graph();
                const std::map<Gate*, std::set<Gate*>> edges = {{m_buf, {m_inv, m_and}}, {m_inv, {m_and}}};
                ASSERT_TRUE(graph->add_edges(edges).is_ok());
                check_edges(*graph);
            }
        }
        TEST_END
    }

    /**
     * get_vertices_from_gates_igraph returns the vertices of the given gates in their order and fails for a nullptr
     * and for a gate without a vertex in the graph.
     *
     * Functions: get_vertices_from_gates_igraph
     */
    TEST_F(NetlistGraphTest, check_get_vertices_from_gates_igraph)
    {
        TEST_START
        {
            auto res = NetlistGraph::from_netlist_no_edges(m_nl.get(), {m_buf, m_and});
            ASSERT_TRUE(res.is_ok());
            const std::unique_ptr<NetlistGraph> graph = res.get();

            // vector of gates
            {
                auto vertices = graph->get_vertices_from_gates_igraph(std::vector<Gate*>{m_and, m_buf});
                ASSERT_TRUE(vertices.is_ok());
                igraph_vector_int_t vec = vertices.get();
                ASSERT_EQ(igraph_vector_int_size(&vec), 2);
                EXPECT_EQ((u32)VECTOR(vec)[0], graph->get_vertex_from_gate(m_and).get());
                EXPECT_EQ((u32)VECTOR(vec)[1], graph->get_vertex_from_gate(m_buf).get());
                igraph_vector_int_destroy(&vec);

                EXPECT_TRUE(graph->get_vertices_from_gates_igraph(std::vector<Gate*>{m_buf, nullptr}).is_error());
                EXPECT_TRUE(graph->get_vertices_from_gates_igraph(std::vector<Gate*>{m_buf, m_inv}).is_error());
            }

            // set of gates
            {
                auto vertices = graph->get_vertices_from_gates_igraph(std::set<Gate*>{m_buf, m_and});
                ASSERT_TRUE(vertices.is_ok());
                igraph_vector_int_t vec = vertices.get();
                EXPECT_EQ(igraph_vector_int_size(&vec), 2);
                igraph_vector_int_destroy(&vec);

                EXPECT_TRUE(graph->get_vertices_from_gates_igraph(std::set<Gate*>{m_buf, nullptr}).is_error());
                EXPECT_TRUE(graph->get_vertices_from_gates_igraph(std::set<Gate*>{m_buf, m_inv}).is_error());
            }
        }
        TEST_END
    }

    /**
     * With dummy vertices, the global input net 'in' gets a dummy vertex with an edge to the buffer and the global output
     * net 'out' one with an edge between it and the AND gate. get_edges returns these two edges as well, while
     * get_edges_in_netlist leaves them out and returns exactly the edges between two gates.
     *
     * Functions: from_netlist, get_edges, get_gate_from_vertex, get_edges_in_netlist
     */
    TEST_F(NetlistGraphTest, check_get_edges_in_netlist_dummy_vertices)
    {
        TEST_START
        {
            auto res = NetlistGraph::from_netlist(m_nl.get(), true);
            ASSERT_TRUE(res.is_ok());
            const std::unique_ptr<NetlistGraph> graph = res.get();

            EXPECT_EQ(graph->get_num_vertices(), 5u);
            EXPECT_EQ(graph->get_num_edges(), 5u);

            const auto edges = graph->get_edges();
            ASSERT_TRUE(edges.is_ok());
            u32 num_gate_edges = 0;
            for (const auto& [src, dst] : edges.get())
            {
                const auto src_gate = graph->get_gate_from_vertex(src);
                const auto dst_gate = graph->get_gate_from_vertex(dst);
                ASSERT_TRUE(src_gate.is_ok());
                ASSERT_TRUE(dst_gate.is_ok());
                if (src_gate.get() != nullptr && dst_gate.get() != nullptr)
                {
                    num_gate_edges++;
                }
            }
            EXPECT_EQ(num_gate_edges, 3u);

            const auto netlist_edges = graph->get_edges_in_netlist();
            ASSERT_TRUE(netlist_edges.is_ok());
            EXPECT_EQ(netlist_edges.get().size(), num_gate_edges);
            EXPECT_EQ(sorted(netlist_edges.get()), sorted(gate_edges()));
        }
        TEST_END
    }

    /**
     * A vertex without an entry in the map from vertices to gates, here created through the constructor that takes an
     * igraph graph and that map, makes get_edges_in_netlist return an error.
     *
     * Functions: NetlistGraph(Netlist*, igraph_t&&, std::unordered_map<u32, Gate*>&&), get_edges_in_netlist
     */
    TEST_F(NetlistGraphTest, check_get_edges_in_netlist_vertex_without_gate)
    {
        TEST_START
        {
            // edges buf -> inv and inv -> 2, where vertex 2 has no gate
            igraph_vector_int_t edges;
            ASSERT_EQ(igraph_vector_int_init(&edges, 4), IGRAPH_SUCCESS);
            VECTOR(edges)[0] = 0;
            VECTOR(edges)[1] = 1;
            VECTOR(edges)[2] = 1;
            VECTOR(edges)[3] = 2;
            igraph_t i_graph;
            const auto err = igraph_create(&i_graph, &edges, 3, IGRAPH_DIRECTED);
            igraph_vector_int_destroy(&edges);
            ASSERT_EQ(err, IGRAPH_SUCCESS);

            NetlistGraph graph(m_nl.get(), std::move(i_graph), {{0, m_buf}, {1, m_inv}});
            EXPECT_EQ(graph.get_num_edges(), 2u);
            EXPECT_TRUE(graph.get_edges_in_netlist().is_error());
        }
        TEST_END
    }

    /**
     * In a ring of two inverters a and b, from_gates with b split gives b a shadow vertex that carries the edge from a.
     * copy() keeps that shadow vertex: the copy has the same vertices, shadow flags, vertices per gate, gates per vertex
     * and edges as the original, and adding an edge to the copy leaves the original unchanged.
     *
     * Functions: from_gates, copy, is_shadow_vertex, get_all_vertices_from_gate, get_gate_from_vertex, get_edges, add_edges
     */
    TEST_F(NetlistGraphTest, check_copy_keeps_shadow_vertices)
    {
        TEST_START
        {
            std::unique_ptr<Netlist> nl = test_utils::create_empty_netlist();
            ASSERT_NE(nl, nullptr);
            const GateLibrary* gl = nl->get_gate_library();

            Gate* a = nl->create_gate(gl->get_gate_type_by_name("INV"), "a");
            Gate* b = nl->create_gate(gl->get_gate_type_by_name("INV"), "b");
            test_utils::connect(nl.get(), a, "O", b, "I");
            test_utils::connect(nl.get(), b, "O", a, "I");

            auto res = NetlistGraph::from_gates({a, b}, {b});
            ASSERT_TRUE(res.is_ok());
            const std::unique_ptr<NetlistGraph> graph = res.get();

            ASSERT_EQ(graph->get_num_vertices(), 3u);
            const auto b_vertices = graph->get_all_vertices_from_gate(b);
            ASSERT_TRUE(b_vertices.is_ok());
            ASSERT_EQ(b_vertices.get().size(), 2u);
            const u32 b_shadow = b_vertices.get().at(1);
            EXPECT_TRUE(graph->is_shadow_vertex(b_shadow));

            auto copy_res = graph->copy();
            ASSERT_TRUE(copy_res.is_ok());
            const std::unique_ptr<NetlistGraph> copy = copy_res.get();

            ASSERT_EQ(copy->get_num_vertices(), graph->get_num_vertices());
            for (u32 v = 0; v < graph->get_num_vertices(); v++)
            {
                EXPECT_EQ(copy->is_shadow_vertex(v), graph->is_shadow_vertex(v));

                const auto gate      = graph->get_gate_from_vertex(v);
                const auto copy_gate = copy->get_gate_from_vertex(v);
                ASSERT_TRUE(gate.is_ok());
                ASSERT_TRUE(copy_gate.is_ok());
                EXPECT_EQ(copy_gate.get(), gate.get());
            }
            for (Gate* g : {a, b})
            {
                const auto vertices      = graph->get_all_vertices_from_gate(g);
                const auto copy_vertices = copy->get_all_vertices_from_gate(g);
                ASSERT_TRUE(vertices.is_ok());
                ASSERT_TRUE(copy_vertices.is_ok());
                EXPECT_EQ(copy_vertices.get(), vertices.get());
            }
            EXPECT_EQ(sorted(copy->get_edges().get()), sorted(graph->get_edges().get()));

            ASSERT_TRUE(copy->add_edges(std::vector<std::pair<u32, u32>>{{b_shadow, 0}}).is_ok());
            EXPECT_EQ(copy->get_num_edges(), graph->get_num_edges() + 1);
        }
        TEST_END
    }
}    // namespace hal
