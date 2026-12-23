# Changelog
All notable changes to this project will be documented in this file.

## [Unreleased]
<!--
  Entries are grouped by what they affect: Core (one sub-heading per component, Boolean functions
  and the Python binding machinery included), Plugins (one sub-heading per plugin), GUI, Examples, and Build
  and dependencies. A Python binding fix goes under the component it binds. Add a new entry under
  the group it belongs to rather than at the top of the section, and create the group if it is not
  there yet.
-->
* Core
  * multi-output LUTs and typed gate parameters
    * **[BREAKING]** multi-output LUT support: complete overhaul of `LUTComponent` and the related INIT APIs, see the API breaks below
    * **[BREAKING]** component factory functions moved from `GateTypeComponent` to the individual component classes as static `create()` methods
    * **[BREAKING]** `Gate::get_init_data()` and `Gate::set_init_data()` replaced with per-pin `get_init_string()` / `set_init_string()`
    * **[BREAKING]** `Gate::get_resolved_boolean_function()` replaced by the new `get_boolean_function()` overloads with `inlined` / `substitute_nets` parameters
    * **[BREAKING]** HGL format version bumped from 4 to 6; gate libraries with version ≤ 5 are no longer read directly and have to undergo an automatic upgrade when loaded
    * added new `Parameter` struct for typed gate-type parameters (Boolean, BitVector, LogicVector, Integer, String, Float, Time, Enum)
    * added parameter support to `GateType` and `DataContainer`, including Python bindings
    * extended the netlist serializer to persist typed `Parameter` values alongside legacy `data` entries
    * API breaks in detail
    * `Gate`
      * **[BREAKING]** removed `get_resolved_boolean_function(pin, use_net_variables)` — use `get_boolean_function(pin, inlined=true, substitute_nets=true)` instead
      * **[BREAKING]** removed `get_init_data()` — use `get_init_string(pin_name)` or `get_init_string(pin*)` instead
      * **[BREAKING]** removed `set_init_data(init_data)` — use `set_init_string(pin_name, hex)` or `set_init_string(pin*, hex)` instead
      * added `get_boolean_function(name, inlined, substitute_nets)` and `get_boolean_function(pin, inlined, substitute_nets)` overloads returning `Result<BooleanFunction>` with optional inlining and net substitution
      * added `get_boolean_functions(only_custom, inlined, substitute_nets)` overload returning `Result<std::unordered_map<std::string, BooleanFunction>>`
      * added `get_init_string(pin_name)` and `get_init_string(pin*)` returning an uppercase hex string for the given LUT output or internal pin
      * added `set_init_string(pin_name, hex)` and `set_init_string(pin*, hex)` for writing a per-pin INIT hex slice
    * `LUTComponent`
      * **[BREAKING]** removed constructor `LUTComponent(component, init_ascending)` — use `LUTComponent::create(configs)` instead
      * **[BREAKING]** removed `is_init_ascending()` and `set_init_ascending()` — per-output-pin bit-order is now encoded in `LUTOutputConfig::is_ascending`
      * added `LUTComponent::LUTOutputConfig` struct holding per-pin INIT identifier, bit offset, bit count, bit order, and input pin list for multi-output LUT support
      * added static factory `LUTComponent::create(configs)` replacing the old constructor
      * added `get_output_pin_config(pin_name)` and `get_output_pin_configs()` accessors
      * added static helpers `extract_init_slice(full_hex, bit_offset, bit_count)` and `splice_init_slice(full_hex, slice_hex, bit_offset, bit_count)`
    * `GateTypeComponent` (factory functions)
      * **[BREAKING]** removed `GateTypeComponent::create_lut_component()` — use `LUTComponent::create()` instead
      * **[BREAKING]** removed `GateTypeComponent::create_ff_component()` — use `FFComponent::create()` instead
      * **[BREAKING]** removed `GateTypeComponent::create_latch_component()` — use `LatchComponent::create()` instead
      * **[BREAKING]** removed `GateTypeComponent::create_ram_component()` — use `RAMComponent::create()` instead
      * **[BREAKING]** removed `GateTypeComponent::create_mac_component()` — use `MACComponent::create()` instead
      * **[BREAKING]** removed `GateTypeComponent::create_init_component()` — use `InitComponent::create()` instead
      * **[BREAKING]** removed `GateTypeComponent::create_state_component()` — use `StateComponent::create()` instead
      * **[BREAKING]** removed `GateTypeComponent::create_ram_port_component()` — use `RAMPortComponent::create()` instead
      * all component constructors (`FFComponent`, `InitComponent`, `LatchComponent`, `MACComponent`, `RAMComponent`, `RAMPortComponent`, `StateComponent`) made private; each class now exposes a static `create()` factory
    * `GateType`
      * added `add_parameter(param)`, `get_parameters()`, `get_parameter(name)`, and `has_parameter(name)` for typed parameter declarations
    * `DataContainer`
      * added `set_parameter(param, value)`, `get_parameter_value(name)`, `get_parameter_declaration(name)`, `has_parameter(param/name)`, `delete_parameter(name)`, and `get_parameters()` for storing and querying typed parameter values on gate instances
  * netlist
    * changed `Net` and `Gate` to identify a pin by pointer identity instead of by value when looking up an endpoint
    * sped up deleting gates, nets and modules, which searched the object vectors of the netlist and of the owning module linearly; every such vector now tracks the positions of its elements and removal is a constant-time swap
    * sped up `Module::is_parent_module_of`, which walked the whole subtree of the module once per endpoint whenever module nets are recomputed; it now walks up the parent chain of the queried module. Together with the constant-time removal, parsing the OpenTitan Earl Grey netlist of 25,906 modules went from 709 s to 31 s
    * fixed `utils::split` reading the last character of an empty string
    * fixed crash when passing a `nullptr` pin to `Net::remove_source` or `Net::remove_destination`
    * fixed Python binding `Grouping.remove_module_by_id` removing the gate with the given ID instead of the module
    * fixed Python binding `NetlistFactory.load_netlist` failing to load a `.hal` file when no gate library file was passed, as the omitted argument arrived as `.` instead of an empty path
    * fixed logging policy: do not crash upon logging to read-only projects, stop logging to project after project closes
    * added `Gate::has_boolean_function`, which checks whether `Gate::get_boolean_function` finds a function for a name or an output pin
    * renamed the Python keyword arguments `recusive` of `Module.contains_module` to `recursive` and `hdl_string` of `NetlistFactory.load_netlist_from_string` to `netlist_string`, matching the C++ parameters
  * module pins
    * sped up assigning gates to a module and removing them from it, `Module::get_pin_by_net` scanned every pin of the module for every net of every gate that enters or leaves it; the pins are now indexed by net
    * added `PinChangedBulkScope`, which collects the pin events of a bulk operation and sends a single `PinEvent::PinsReload` per affected module instead. Assigning gates to modules opens one, while interactive pin changes keep their fine-grained events
    * changed the default pin order of both `Module::create_pin_group` overloads from ascending to descending, in C++ and in Python, matching the order the GUI, the dataflow analysis and the module identification produce. In Python, `start_index` now defaults to the index of the last pin for a descending group and to 0 for an ascending one
    * fixed `Module.pins` and `Module.pin_groups` raising a `TypeError` whenever they were read from Python
    * fixed `Module::set_pin_group_direction` sending a `GroupTypeChange` pin event instead of `GroupDirChange`
    * fixed the pin events of assigning several pins to a group being delivered in pin ID order rather than in the order the rows come were created, which could crash the pins tree of the GUI
  * gate library
    * added the `GateTypeProperty::delay` gate type property for dedicated delay cells, such as those of a clock distribution network, which HGL files read and write as `delay`
    * added the `GateLibrary::get_parse_status` function which can report whether parsing failed do to required upgrade to new .hgl format
    * added an upgrade function to convert gate libraries from older .hgl file format to latest version
    * fixed reloading a gate library destroying the library a netlist was built against, which silently replaced every gate type of that netlist. Gate libraries are now owned through a `shared_ptr` and outlive both the netlists and the Python handles that refer to them
    * fixed `GateLibraryManager.get_gate_libraries` handing each library to Python as a newly constructed `shared_ptr` over a pointer it had only borrowed, which freed the library twice
    * fixed `GateLibrary::get_path` and the `path` property returning the name of the library instead of its path
    * fixed `GateLibrary.get_gate_location_data_identifiers` being registered under the name of `get_gate_location_data_category` in Python
    * fixed `GateTypeProperty.fifo` being bound to `ram` in Python
    * fixed `GateType.components` raising a `TypeError` whenever it was read from Python
    * fixed Python property `GateLibrary.gnd_gate_types` returning the VCC gate types
    * renamed the Python keyword argument `pin_name` of `GateType.add_boolean_function` to `name`, matching the C++ parameter
  * Boolean functions
    * sped up `BooleanFunction::compute_truth_table` by evaluating 64 rows of the table at once instead of running a symbolic execution per row. Applies to single-bit functions of bitwise operations whose variables are all part of the truth table
    * raised the limit on the number of variables a truth table may be computed for from 10 to 20, see `BooleanFunction::MAX_TRUTH_TABLE_VARIABLES`
    * sped up the evaluation of Boolean functions, `BooleanFunction::operator<` compared two functions by building and comparing their reverse polish notation strings
    * sped up evaluation with constant inputs by about 3x by folding the values directly instead of building a Boolean function per operation
    * added constant folding for the `Sdiv`, `Udiv`, `Srem` and `Urem` operations
    * added simplification rules for the word level operations: extensions to the width the value already has, nested extensions and slices, slices that fall into one half of a concatenation or into either part of an extension, unsigned comparisons against zero and the maximum, equality of a value with its own negation, and single bit equalities and selections
    * fixed deadlock and memory leak which could occur when `abc_simplification` failed
    * fixed `BooleanFunction::simplify` leaking about 376 KB on every call that reached the ABC simplification, as neither the ABC network built for it nor the strings handed to ABC were freed
    * fixed the constant folding of `Add` and `Sub` masking the result to 32 bit before cutting it to the operand width, so for operands of 33 to 64 bit the upper bits of the result were always zero
    * fixed `Eq` reporting a definite inequality when an undefined bit could have made the two values equal, it now reports an undefined result like the other comparisons do
    * fixed `BooleanFunction::to_string` reading past the end of its digit table when a bit-vector that contains an `X` or `Z` is converted to an octal or hexadecimal string
    * fixed `BooleanFunction::from_string` rejecting Liberty expressions that combine Liberty-only syntax such as `A'` or `+` with spaces around the operators; if neither grammar accepts an expression, it is parsed once more with every space removed, added as `BooleanFunctionParser::ParserType::LibertyNoSpace`
    * changed `BooleanFunction.nodes` from a method to a read-only property in Python, which is what its documentation always claimed
    * added `BooleanFunction::from_string()` overload accepting a `var_sizes` map for multi-bit variables, e.g. those compared against multi-bit constants in parameter equality checks
    * added `Eq`, `Add`, `Sub`, `Mul`, and ternary `Ite` operations to `BooleanFunction` and its parser
    * added support for parsing multi-bit constants and variables in `BooleanFunction`
  * SMT
    * added `to_string` to `SMT::QueryConfig`, `SMT::Model` and `SMT::SolverResult`, so that all four SMT types offer it the way `SMT::Constraint` already did, and `__str__` to all four in Python
    * added `SMT::SymbolicState::get_bindings`, which returns the variables bound in a symbolic state indexed by their name
    * added Python bindings for `SMT.SolverCall` and `SMT.Solver.to_smt2`, and the missing `Bitwuzla` value of `SMT.SolverType`. Without `SolverCall`, neither `QueryConfig.with_call` nor `Solver.has_local_solver_for` could be called from Python
    * fixed the printed form of an `SMT::Model` starting with a stray comma, `{, A:5}` instead of `{A:5}`
    * fixed `SMT::Solver::has_local_solver_for` testing `SolverCall::Binary` in both of its branches, so library availability always reported `false`
    * fixed `SMT::SymbolicState::set` using `emplace`, which leaves an existing binding untouched, so setting a variable a second time did nothing
    * fixed `SMT.SymbolicExecution.evaluate` raising a `TypeError` on every call from Python, as both overloads returned an unregistered `Result` instead of unwrapping it
  * netlist traversal
    * added `NetlistTraversalDecorator::get_gates`, the traversal that the other traversals of the decorator are special cases of: where a traversal stops is now said by a `TraversalStop` of `at_match`, `at_mismatch` or `never`, and its direction by a `TraversalDirection`, instead of a pair of booleans
    * added `NetlistTraversalDecorator::make_traversal_cache` and `get_gates` overloads that share results across calls through a `TraversalCache`. The specific traversal a cache answers for is set at creation, so a cache can never be consulted by a walk with different parameters
    * added `NetlistTraversalDecorator::get_shortest_path` overloads that end at any gate of a module and that connect two modules. The former existed only as a free function in `netlist_utils` before, the latter is new
    * renamed `NetlistTraversalDecorator::get_next_combinational_gates` to `get_combinational_cone`, which is what it returns, and removed the raw result-map cache parameter from it and from `get_next_sequential_gates` in favour of a `TraversalCache`. The Python bindings of both now default `forbidden_pins` to an empty set like the C++ side always did
    * moved `get_common_inputs`, `get_gate_chain` and `get_complex_gate_chain` from `netlist_utils` onto `NetlistTraversalDecorator` and deprecated the originals
    * deprecated the four `netlist_utils::get_path` overloads, which despite the name return every gate of a cone rather than a path, in favour of `NetlistTraversalDecorator::get_gates` with a negated condition and `TraversalStop::at_mismatch`
    * deprecated the three `netlist_utils::get_shortest_path` overloads in favour of `NetlistTraversalDecorator::get_shortest_path`, and `netlist_utils::get_ff_dependency_matrix` in favour of the one in the Boolean influence plugin
    * deprecated `netlist_utils::get_nets_at_pins` without a relocation: `Gate::get_fan_in_net` and `get_fan_out_net` already provide the lookup, and it has no callers
    * added a warning, once per function and process, when a deprecated `NetlistUtils` function is called from Python, naming its replacement
    * fixed `get_next_sequential_gates`, `get_combinational_cone` and `get_next_sequential_gates_map` returning results with gates missing through a shared cache when the netlist contains a combinational cycle, which is how the Boolean influence plugin produced a wrong flip-flop dependency matrix on such netlists. A cache entry is now published only once its net, and any cycle it belongs to, is fully explored
    * fixed the deprecated `NetlistUtils` bindings handing out gates and nets without keeping the netlist alive for as long as Python refers to them
  * progress and layout reporting
    * added `user_feedback::ProgressScope`, `LayoutLocker` and `ProgressPrinter` to the core: a scope brackets an operation in the progress display of the user interface, a locker suppresses layout updates while it exists, and a printer reports progress to the terminal and the user interface at once. All three do nothing when no user interface is loaded, so a plugin no longer needs a `GuiExtensionInterface` and a callback of its own to report progress, and the copies of `GuiLayoutLocker` in the dataflow analysis and the module identification are gone
    * added `UIPluginInterface::set_progress` next to the existing `set_layout_locker`, and `plugin_manager::get_ui_plugin` to look the user interface up at runtime
    * fixed the progress overlay of the graph view never being dismissed after a module identification run, and staying up after a dataflow analysis started from a script, which only reported the analysis as finished from its plugin dialog
    * fixed the progress overlay being dismissed while the layout updates deferred during a dataflow analysis were still being applied
    * fixed the GUI freezing while a dataflow analysis reported its progress from its worker threads; progress reported from another thread is now posted to the GUI thread
  * plugin system
    * added `ProgramOptions::add_flags` that takes the flags and parameters as vectors so that they can be assembled at runtime
    * added Python bindings for `ProgramOptions`, `ProgramArguments` and `FacExtensionInterface`, and for the remaining functions of `plugin_manager`, exposing the `initialize` and `silent` parameters of `get_plugin_instance`
    * added `log_trace`, `log_debug`, `log_info`, `log_warning`, `log_error` and `log_critical` to `hal_py`, which take the channel first like the C++ macros and prefix every severity but `info` with the file and line of the calling Python code
    * fixed a Python interpreter that loaded the HAL plugins segfaulting on the way out unless it unloaded them again by hand, as the plugin libraries were closed while the parser and writer registries still held a factory function out of each of them
  * Python bindings
    * added a test that calls every no-argument binding reachable from a small netlist and imports every plugin module, so that a binding which compiles and only fails when called is caught
    * fixed every binding that hands out a borrowed object to keep its **owner** alive rather than the object it was read from, through the new `hal::borrowed()` call policy that replaces `py::return_value_policy::reference_internal`. Before, dropping a netlist left gates, nets, modules, endpoints and pins read from it pointing into freed memory, and a module read from a gate was tied to that gate although the netlist owns it
    * fixed the decorators storing a reference to the netlist or net they were constructed from without keeping it alive
    * fixed `DataContainer` and `ProjectDirectory` leaking every instance created from Python, as each was bound with a holder that never frees; `ProjectManager.get_project_directory` leaked a copy on every call

  * subgraph netlist decorator
    * changed `get_subgraph_function` and `get_subgraph_function_inputs` to stop at gates that are not combinational or have no Boolean function for the output pin they are reached through, even if these gates are part of the subgraph; the net driven by that output pin becomes a variable of the function. Before, both tried to compose such gates and failed, e.g., at every flip-flop, so passing a module or all gates of a netlist failed as soon as the logic reached a flip-flop, a memory, or a vendor buffer without a function
    * changed the cache of `get_subgraph_function` to a `SubgraphFunctionCache` that `make_subgraph_function_cache` creates for one subgraph and that `get_subgraph_function` takes in place of the subgraph. A cached function depends on the subgraph it was composed in, so the former map cache returned wrong functions when shared across calls with different subgraphs. The overloads taking a subgraph and a cache map are removed. In Python, the cache is `hal_py.SubgraphFunctionCache`, which keeps the decorator and its netlist alive; the former dict cache was copied for every call and never filled
    * added a `get_subgraph_function_inputs` overload taking a `SubgraphFunctionCache` in place of the subgraph, which shares the inputs determined for the gate outputs of the subgraph across calls just as `get_subgraph_function` shares their functions
    * changed `get_subgraph_function` and `get_subgraph_function_inputs` to also stop at a gate of the subgraph whose Boolean function cannot be built in terms of nets, e.g., because one of its input pins has no net or a gate parameter it depends on has no value, and to log a warning; the net driven by the output pin the walk reached the gate through becomes a variable of the function. Before, such a gate failed the whole call
    * fixed `get_subgraph_function` and `get_subgraph_function_inputs` composing a global input net that has a source, e.g., the pad net of a bidirectional buffer, through that source whenever the walk reached it on the way, while the same net was a variable when the walk started at it. A global input net is now a variable wherever the walk reaches it
    * changed the module overloads of `copy_subgraph_netlist`, `get_subgraph_function`, and `get_subgraph_function_inputs` to include the gates of all submodules of the module in the subgraph, which were left out before
    * changed the deprecated `netlist_utils::get_subgraph_function` to neither read nor fill the cache passed to it
    * sped up `get_subgraph_function` and `get_subgraph_function_inputs`, which searched the list of subgraph gates linearly for every net they visited
    * fixed `get_subgraph_function` and `get_subgraph_function_inputs` dereferencing a `nullptr` net when also given no gates or a `nullptr` gate, and these and `copy_subgraph_netlist` crashing on a `nullptr` module. Gates and nets of another netlist are now reported as errors as well
* Plugins
  * clock tree extractor
    * added the `clock_tree_extractor` plugin, which recovers the clock distribution network of a gate-level netlist. Starting at the clock pin of every flip-flop it walks against the signal direction through buffers, inverters, delay gates, clock gates and toggle-flip-flop clock dividers up to the global input nets that drive them, and returns the result as a `ClockTree`. Reconvergent clock networks, i.e. meshes, are extracted as well.
    * added `ClockTree::from_netlist` that extracts the clock tree of a netlist
    * added `cte::export_dot`, bound to Python as `ClockTree.export`, that writes a clock tree as a DOT graph. A gate is placed at its location, or at the coordinates read from the two gate parameters named by `x_key` and `y_key`, which unlike a location can be negative
    * added `ClockTree::get_subtree` that returns the clock tree below a gate or net as a `ClockTree` of its own
    * added `ClockTree::get_neighbors`, bound to Python as `get_parents` and `get_childs`, that returns the gates and nets directly upstream or downstream of an object in the clock tree
    * added `ClockTree::get_gates`, `get_nets`, `get_all` and `get_netlist` that list the gates and nets of a clock tree and hand back the netlist it was built from
    * added `ClockTree::get_vertex_from_ptr`, `get_ptr_from_vertex`, `get_vertices_from_ptrs` and `get_ptrs_from_vertices` that translate between gates or nets and their igraph vertex IDs, and `ClockTree::get_igraph` that exposes the underlying `igraph_t` to C++ callers
    * added `ClockTree::get_diagnostics`, which lists what the extraction had to skip, e.g., a flip-flop whose clock pin has no net or a clock net with several drivers, as `Diagnostic` objects holding a `Severity`, a `DiagnosticCode`, the gate or net concerned and a message
    * added `recover_branches`, bound to Python as `ClockTree.get_branches`, that returns every path from a root to a sink of a clock tree; a gate or net reached over several paths is part of several branches
    * added `ClockTree::get_roots` that returns the igraph vertex IDs of the roots of a clock tree to C++ callers
  * clock tree viewer
    * added the `clock_tree_viewer` plugin, which plots a clock tree in the GUI at the coordinates of its gates, read from the gate parameters `X` and `Y` or from the location of each gate. A gate takes the color of its module, its grouping or the selection, as in the graph view, and the gates selected in HAL are highlighted in the plot
    * added a toolbar to the viewer to extract and plot the clock tree of the loaded netlist, zoom to the whole tree or to the highlighted gates, and save a picture of the whole tree
    * added the Python functions `show_clock_tree()`, which plots a clock tree in the viewer, and `highlight_gates()`, which highlights gates in the plot
  * dot viewer
    * added the `dot_viewer` plugin, which renders a Graphviz `.dot` file inside the GUI and, for a file written by another HAL plugin, ties the graph to the netlist
    * added Python function `load_dot_file()` to open a `.dot` file in the viewer
  * HAWKEYE
    * restructured HAWKEYE for improved usability
      * replaced `RegisterCandidate`, `RoundCandidate` and the free S-box functions of HAWKEYE with a single `CipherCandidate` that analyzes a candidate in place instead of copying it into a netlist of its own
      * added `CipherCandidate::identify_sboxes` that identifies every S-box of a candidate at once and annotates it with the outcome
      * added `CipherCandidate::create_modules` that writes a candidate back into the netlist as a module hierarchy of the candidate, its state register, and one submodule per identified S-box
      * added the HAWKEYE S-box database to the build directory so that it is found at runtime
    * improved speed of HAWKEYE candidate search and identification
      * fixed the round function of HAWKEYE walking every path from each flip-flop of the register rather than every gate, which is exponential in a cone of logic that reconverges
      * sped up the S-box identification of HAWKEYE by tabulating each output over the state and the control inputs together and reading the assignment of the control inputs out of that one table, instead of substituting the control values and tabulating anew for each of up to 256 assignments
      * changed the round function of a HAWKEYE candidate to determine which flip-flops each of its gates depends on only when the S-box search asks for it
      * added a limit to the canonical form search behind an S-box lookup, which finishes quickly for a real S-box but does not terminate in reasonable time for a table that is close to linear. A table that maps 0 to 0 takes a search of its own, which can hit the limit for a real S-box, e.g., AES XORed with `0x63`, so `SBoxDatabase::lookup` skips that one output constant and `SBoxDatabase::add` leaves it out
      * sped up `SBoxDatabase::lookup` for a table that matches no S-box of the database, which took about 20 s for an 8-bit table as it ran the canonical form search once per output constant; the differential spectrum of the table is now compared with those of the database entries first, which rejects such a table in 0.03 s
    * bugfixes
      * fixed the candidates of HAWKEYE being ordered by the addresses of their gates, which made the result of `detect_candidates` differ between runs of the same binary
      * fixed `RegisterCandidate::operator==` never reporting a round-based candidate as equal to itself
      * fixed the S-box search of HAWKEYE calling `std::includes` on the unsorted result of `get_unique_predecessors`, which made the number of located S-boxes differ between runs of the same binary
      * fixed the linear independence check of HAWKEYE shifting by more than the width of its type for S-boxes of more than 6 bits, which is undefined and made the check operate on garbage for 7-bit and 8-bit S-boxes
      * fixed the S-box identification of HAWKEYE keeping the wrong outputs of an S-box with more outputs than inputs: the elimination that selects the independent outputs reused pivots, which got the rank wrong, and took the complement of another output, e.g., a key addition with the key bit held at 0, for an independent one. On a synthesized AES-128 netlist all 16 S-boxes are now identified instead of 6
      * fixed the S-box search of HAWKEYE splitting a component into groups of 2 flip-flops, so that the 2-to-4 predecoders synthesis may put at the inputs of an S-box passed for many small S-boxes, 64 on a synthesized AES-128 netlist; a group now needs at least 3 flip-flops, as a whole component always did
      * fixed `SBoxDatabase::lookup` never terminating for an 8-bit S-box that is not contained in the database, as it counted the constant it adds to the outputs in a `u8`, which never reaches 256
      * fixed `SBoxDatabase::store` reporting a failure although it had written the database, and made it report one if the file cannot be opened
      * fixed `hawkeye.DetectionConfiguration` and `hawkeye.SBoxDatabase` leaking every instance created from Python, `SBoxDatabase.from_file` leaked 25 KB per call
      * fixed `CipherCandidate::detect` giving every configuration after a `CHECK_FF` configuration a graph without edges, so that these configurations found no candidates: the `CHECK_FF` configuration moved the flip-flop successors that all configurations filter out of the shared map
  * simulation
    * added selecting the nets of the waveforms selected in the waveform viewer in the graph view as well
    * changed adding waveforms, through `Add waveform net` in the toolbar or on the result page of the simulation wizard, to group the waveforms of each pin group the added nets belong to once all nets of the group are shown ungrouped; before, nets added after the simulation always showed up as single waveforms
    * simulation wizard
      * added `Load data from file` to the manual input page, which fills the input table from a SALEAE directory, a VCD or a CSV file so that the data can be edited before simulating
      * added a `Display values as hex numbers` switch to the input table, and changed the table to accept values in the `0x`, `0o`, `0b` and the Verilog `'h`, `'o`, `'b`, `'d` notations as well as `"<character>` for the code of a character, each checked against the width of the pin group
      * changed the input columns of the simulation wizard to list the nets of a descending pin group from the highest index down, so that the bits of an entered value land on the nets in the order the group declares
      * changed the window title from `Empty Wizard` to `Simulation Wizard` and greyed out the input method that is not selected
      * changed the wizard to ask before it resets a controller that already has gates or waveform data and deletes its simulation data
      * fixed editing a time in the middle of the input table replacing it with the previous time plus 1000 as if it were the last row; it is now kept if it lies between its neighbours and replaced by their midpoint otherwise
      * fixed the wizard opening on the previously shown simulation controller right after a new one was created, which reset that controller and deleted its simulation data; creating a controller, or opening a saved one through `Open input file`, now switches to its tab
      * fixed the wizard starting with the wave data and net groups of the previous run, its SALEAE directory and the controller are now reset when the wizard opens
      * fixed the input table of the wizard listing every input once more each time its page was entered again, e.g., after going back, and HAL then crashing on `Next`
    * bugfixes
      * fixed the debug dump of the SALEAE directory that was printed to the console whenever waveforms were loaded
      * fixed the waveform viewer keeping the tab of a simulation controller that was deleted, e.g., from Python, and dereferencing the deleted controller from it
      * fixed the waveform viewer keeping the waveforms and groups of a simulation controller in its tab after the controller was reset, e.g., by the simulation wizard, and crashing on the next selection in the graph view
      * fixed the value of a waveform group being computed with the first net as LSB in `WaveDataGroup::recalcData`, `WaveDataProviderGroup` and `WaveGroupValue` while the rest of the viewer takes the first net as MSB, so the same group showed different values depending on where it was evaluated
      * fixed a net that belongs to several simulated pin groups being grouped into whichever of them came first in an unordered set; module pin groups still take precedence over gate pin groups, followed by groups whose pins are all outputs and then by the alphabetically first name, ignoring case. Computing the net groups again no longer adds them a second time
      * fixed the waveform tree losing the expanded or collapsed state of its groups whenever its items are reordered, e.g., after a drag and drop
      * fixed dropping a waveform onto a group in the waveform tree always inserting it as the first entry of the group regardless of the drop position
  * dataflow analysis
    * fixed running the dataflow analysis from the command line with `--dataflow`, which failed with "no gate types specified"
    * fixed the dataflow analysis blocking a thread when it wrote its results, progress was reported while the lock that guards the results was held
    * fixed the dataflow analysis missing edges between flip-flops wherever the fan-out of a net reconverges: a traversal does not enter a net twice, so the nets on a second path to it never received what the shared cache held for it, and neither did every later traversal that found these nets in the cache. On two synthesized AES-128 netlists about 1 % of the edges were missing, which split a 128-bit register into groups of 120 and 8 flip-flops. The known net groups that precede a gate were collected with the same defect
    * fixed `with_flip_flops`, `with_gate_types` by property, `with_known_structures` by gate type and `with_known_groups` by gate ID of the dataflow `Configuration` dereferencing a missing netlist, e.g., after `Configuration(None)` in a script whose netlist failed to load; they now log an error and return the configuration unchanged
    * changed `create_modules` to create the pin groups of a DANA module in descending order
    * `Result::write_dot` now returns the path it wrote to, as it replaces a wrong extension
    * changed the plugin dialog to no longer open the written `.dot` graph in the DOT viewer unprompted
    * fixed `dataflow.Configuration` leaking every instance created from Python
    * fixed `Result::merge_groups` reading the gates of a merged group after erasing them, a use-after-free that left the gates pointing to the old group or, with GCC's standard library, failed with `unordered_map::at` (`IndexError` in Python). It also kept iterators that inserting the new group could invalidate
    * fixed `Result::split_group` leaving the neighbors of a split group pointing to the old group and not to the new ones, so that a later `merge_groups` of such a neighbor failed
    * added the first tests of the dataflow analysis (`runTest-dataflow`), covering the configuration, the analysis, the result API including writing DOT and text files, creating modules, and merging and splitting groups, and the command line and GUI interfaces of the plugin
  * graph algorithm
    * added `NetlistGraph::from_gates` that builds a graph from a subset of the gates of a netlist, optionally representing a gate by a primary and a shadow vertex so that feedback through it does not close a cycle
    * fixed `NetlistGraph` destroying an igraph graph that was never created when `from_netlist` or `copy` fail before creating it
    * made `NetlistGraph` non-copyable, as the implicitly generated copy shared the igraph internals between two objects that both freed them
    * fixed `NetlistGraph` never being freed by Python, as its factories hand over ownership but it was bound with a non-owning holder; every graph built from a netlist leaked
    * added Python bindings for `NetlistGraph::from_gates`, `is_shadow_vertex` and `get_all_vertices_from_gate`
    * fixed `NetlistGraph::get_edges`, `get_edges_in_netlist` and the three `add_edges` overloads never freeing the igraph vector they fill with the edges, which leaked 16 bytes per edge on every call, and `get_vertices_from_gates_igraph` not freeing its vector when it fails
    * added the first tests of the graph algorithm plugin (`runTest-graph_algorithm`), which cover the edge functions, `get_vertices_from_gates_igraph` and `copy` of `NetlistGraph`
    * fixed `NetlistGraph::get_edges_in_netlist` returning a pair of `nullptr` for every edge at a dummy vertex; it now leaves these edges out and, instead of a warning per edge, logs one debug message per call that leaves edges out. A vertex that is missing from the map of vertices to gates now gives an error instead of a pair of uninitialized pointers
    * fixed `NetlistGraph::copy` dropping the shadow vertices of a graph built by `from_gates` with split gates, so that `is_shadow_vertex` and `get_all_vertices_from_gate` did not report them on the copy
  * FSM solver
    * changed the API of `solve_fsm` into a single function that is set up through a `Configuration` object, which also selects between the SMT and the brute force approach
    * changed `solve_fsm` to report the value of each configured output of the FSM in each state, annotating the states of the DOT graph with it
    * changed `solve_fsm` to no longer write a file on its own, the DOT graph is now rendered by calling `generate_dot_graph` on the returned state transition graph
    * changed `solve_fsm` to no longer open the graph in the dot viewer unprompted, use `dot_viewer.load_dot_file` to display it
    * added `to_string` and `write_txt` to the state transition graph, printing the full conditions of all transitions together with a legend that maps the state bits, the outputs, and every net variable of a Boolean function back to the netlist
    * added tests
    * removed the debug output that `solve_fsm` printed to stdout on every run
    * fixed `solve_fsm` crashing on a nullptr in the state register, which is now rejected with an error naming its index, as is a nullptr in the transition logic
    * fixed `solve_fsm` interpreting a user-provided initial state with the wrong bit order
    * fixed `solve_fsm` leaving the negated internal state of a flip-flop in its next-state function as a free input
    * fixed `solve_fsm` crashing when the next state of a flip-flop depends on its current state and the matching state output is not connected
    * fixed `solve_fsm` deriving a wrong next state, depending on memory layout, when a state flip-flop that depends on its own state is fed directly by another one
    * fixed `solve_fsm` corrupting states with bit 31 or above set, and with them the exploration of state registers wider than 31 bits
  * netlist preprocessing
    * added an optional gate scope to the preprocessing functions, restricting which gates may be modified or deleted and defaulting to the entire netlist
    * changed `split_shift_registers` and `unify_ff_outputs` to assign newly created gates to the module of the gate they replace instead of always to the top module
    * fixed `simplify_lut_inits` crashing on a LUT whose output pin is unconnected
    * fixed `remove_unconnected_gates` looping forever if a gate could not be deleted
    * fixed `remove_redundant_gates` treating two flip-flops as duplicates although they have different initialization values
    * fixed `create_multi_bit_gate_modules` and `create_nets_at_unconnected_pins` handing out modules and nets to Python without keeping the netlist alive
    * sped up `remove_redundant_logic_trees`, which determined the inputs of every output net of a combinational gate from scratch, over all combinational gates of the netlist; the inputs of logic the output nets have in common are now shared through a `SubgraphFunctionCache`
  * Xilinx toolbox
    * added `remove_no_load_wires` to delete the `NLW_<instance>_<pin>_UNCONNECTED` nets that Vivado writes for unused output pins, available from the GUI context menu as well
    * added an optional gate scope to the preprocessing functions, restricting which gates may be modified or deleted and defaulting to the entire netlist
    * changed the members of `xilinx_toolbox::LOC` to be default-initialised, `loc_type` to `PIN` and both coordinates to `0`
    * added tests
    * fixed `split_luts` crashing on a Xilinx `LUT6_2` that only uses one of its two output pins
    * fixed the documentation of `split_shift_registers`, which claimed that only `SRL16E` is supported although `SRLC32E` is handled as well
    * **[BREAKING]** `split_luts(Netlist*, gates)` and `split_shift_registers(Netlist*, gates)` take an optional `create_module` parameter as third argument; added `split_luts(std::vector<Gate*>, create_module)`, `split_lut(Gate*, create_module)`, `split_shift_registers(std::vector<Gate*>, create_module)`, and `split_shift_register(Gate*, create_module)`
    * changed `split_shift_registers` to also handle `SRL16` and `SRLC16E`
    * added a plugin parameter dialog to the GUI extension for splitting all LUTs and shift registers of the netlist
    * added comprehensive tests for the split-LUT and split-shift-register functions
    * fixed revert not working properly after an INIT string change
  * bit-order propagation
    * changed the interface to speak in a `BitOrder`, which is the order of one module pin group, and a `BitOrderResult`, which is what a propagation reports, instead of maps
    * added tests
    * fixed bug in the bitorder propagation algorithm that would assign a wrong propagation order if pingroups with direction none were given as parameters
  * Boolean influence
    * fixed `get_ff_dependency_matrix` dereferencing an uninitialized pointer on every call
    * fixed the four functions that return influences per net handing out the nets to Python without keeping the netlist alive, as nothing protected a borrowed object sitting in a dict key
  * module identification
    * changed the pin groups of an identified module to be descending. The pin indices are unchanged, and the `CTRL` group is now of type `control` instead of `enable`
    * fixed `CandidateType.addition_offset` being bound to `addition` in Python, which made the two indistinguishable
    * sped up generating the functional candidates of a structural candidate, which determined the inputs of each of its output nets from scratch; the inputs of logic the output nets have in common are now shared through a `SubgraphFunctionCache`
  * gate libraries
    * **[BREAKING]** removed `XILINX_SIMPRIM.hgl` from the distribution
    * updated `XILINX_UNISIM.hgl` and `XILINX_UNISIM_hal.hgl` with multi-output LUT type definitions for all `LUT6_2` variants
    * updated `ice40ultra.hgl`, `ice40ultra_hal.hgl`, and `example_library.hgl` with multi-output LUT support
    * bumped the HGL format version to 6 for all shipped libraries
    * fixed flip-flop and latch pins of `lsi_10k.hgl` that had no pin type: the synchronous clear `CR` of `FDS2*` is now of type `reset` and the load enable `LD` of `FDS2L*` of type `enable`, and the latches `LD1`–`LD4`, `LSR2`, and `RAM1` type their data inputs as `data`, their gates and write and read enables as `enable`, and their asynchronous clear and preset inputs as `reset` and `set`
    * fixed wrong pin types of the `lsi_10k.hgl` flip-flops: the asynchronous preset `SD` is now of type `set` instead of `reset`, the `K` input of the JK flip-flops of type `data` instead of `reset`, the scan enable `TE`, which selects between `D` and `TI`, of type `select` instead of `enable`, and the tristate output enable `RD` of `FD2TS*` of type `enable` instead of `data`
  * HGL parser and writer
    * bumped the format version from 4 to 6; added serialization for typed parameter declarations and multi-output LUT configurations
    * fixed the upgrade of gate libraries to format version 6 leaving multi-output LUTs such as `LUT6_2` and `LUT2_D` in the old LUT format, which the parser then read as LUTs without any function: every LUT output is now migrated to depend on all inputs and the whole INIT value, as in the old format, an upgrade that cannot migrate every cell fails instead of marking the file as version 6, and libraries left incomplete by the earlier upgrade are upgraded again
    * the HGL parser rejects LUT configurations without `output_pins` instead of creating a LUT without any function
  * Verilog writer
    * changed the parameter output to `write_typed_parameter_value()` based on the `Parameter` type; removed the `valid_types` whitelist
  * Verilog parser
    * changed generics to be parsed into typed `Parameter` objects stored via `DataContainer::set_parameter()` instead of `set_data()`; vector parameters are normalized to uppercase
    * added support for a port expression in a module header that is a concatenation, e.g. `.sum({\<const0> ,\^sum [1:0]})`, which Vivado writes for a port that is partly constant; every hierarchical Vivado netlist with such a port failed to parse before
    * changed the choice of the top module to honour a module marked `(* top = 1 *)`, as Yosys writes it, before falling back to the one module nothing instantiates; a Yosys netlist that keeps unused modules failed as ambiguous before, and the error now names the candidates
  * VHDL parser
    * changed generics to be parsed into typed `Parameter` objects; existing HAL projects are converted from the old `data`-based storage
    * fixed the `'0'` and `'1'` literals being left without a driver whenever the netlist already contains a GND or VCC instance; each literal now gets a GND or VCC gate of its own, and an instance that is in the netlist drives only what it drives there
  * Liberty parser
    * fixed the Liberty parser rejecting a `type` group that declares `bit_to`
  * GUI extension demo
    * fixed `ParameterType.Module` being bound to `Gate` in Python, which made the two indistinguishable
    
* GUI
  * module and gate pins
    * changed the pin tree of a module to show the number of pins of each group and its order, ↑ for ascending and ↓ for descending, in a `Size/Index` column right after the name, which also holds the index of each pin; the pin tree of a gate shows the number of pins and the order of each group in its `Index` column
    * added `Automatically rename pins` to the context menu of a pin group, which renames every pin of the group to `<group name>(<index>)`
    * added `Set focus to pin` to the context menu of a pin in the pin tree of a gate and of a module, which moves the sub-focus of the graph view to that pin
  * misc
    * updated the gate library wizard to support multi-output LUT type creation and INIT configuration per output pin
    * changed the gate library loading policy : if old .hgl format gets detected it will request to run automated upgrade
    * changed the context menu for data in the selection details, which can now add, modify, or delete data rows
    * added feature in Help->About, version string can be selected for copy to clipboard
    * added restoring the GUI layout of the previous session on start
    * changed the plugin manager of the GUI to unload a plugin, and the dependencies it pulled in, right after loading it to read its description, so that only plugins requested by the user or required by such a plugin stay loaded
    * added context menu entries to the GUI for `remove_buffers`, `unify_ff_outputs`, `split_luts`, and `split_shift_registers`, each applicable to the current selection or to the entire netlist
    * changed duplicating a view to place the modules and gates of the copy where they are in the original instead of laying the copy out anew
    * changed the modules widget to list the nets that belong to no module, i.e., the global inputs and outputs of the netlist and nets without any source or destination, below the top module when nets are shown, so that every net of the netlist appears in the tree
  * bugfixes
    * fixed gate library parsing error when creating new project by loading the parser plugin
    * fixed the module trees keeping a net under its module after the net was marked as a global input or output, and leaving a net out after it was unmarked
    * fixed clicking a module in the modules widget not updating the selection details after a module had been deleted or moved to another parent, e.g., by a second dataflow analysis run, until something was selected elsewhere
    * fixed the GUI crashing when rename icon got clicked in module widget before anything was selected
    * fixed `Number of nets` in the details of a module showing the number of internal nets; it now counts every net with a source or a destination inside the module, as `Module::get_nets` returns them
    * fixed the GUI crashing when a pin group that still holds pins is deleted
    * fixed the GUI crashing when `Delete pin group` is chosen for a group that holds a single pin named like the group
    * fixed toggling a pin group between ascending and descending losing the direction and the type of the group, and deleting a pin group creating the single-pin groups for its pins without direction and type
    * fixed the pin tree of a module showing a pin group without its pins after the group was moved to another row, by dragging it or by toggling it between ascending and descending, until the module was selected again. Toggling a group now also keeps it expanded
    * fixed a module that reuses the ID of a deleted module being shown with the color icon of the deleted one in the selection details
    * fixed behavior of an isolated view which is not bound to a module not to remove all gates when module gets deleted
    * fixed the GUI at times not registering the first change to a netlist after start, and so not offering to save it on close
    * fixed unloading the waveform viewer or the DOT viewer plugin leaving its dock button behind
    * fixed the GUI crashing when a project is closed and another one is opened or imported in the same session while the center area holds more than one widget, e.g., the DOT viewer next to the graph views; closing the project removed only half of the widgets of the center area
    * fixed the GUI crashing when the selection is to be brought into view before the graph view has rendered its layout, e.g. by `GuiApi::selectGate` with `navigate_to_selection` set right after opening a netlist, the scene had no item for the selected element yet
    * fixed the GUI dropping an unrelated gate from the selection instead of the net itself when a selected net is deleted
    * fixed the GUI crashing when a script run from the Python editor, e.g. `dataflow.Result.create_modules`, moves all gates of an unfolded module shown in a view into a new submodule and then changes another module
    * fixed the GUI re-laying out its graph views once per gate while a preprocessing function invoked from a context menu deletes or replaces many of them
    * fixed the GUI hanging for minutes when a module with many gates is selected
    * fixed the GUI stalling when a large module is unfolded within a list of modules
    * fixed the Python editor and the comment editor hanging when the search string is empty or the regular expression matches an empty string
    * fixed Python editor tabs repeating part of a file name with several dots, e.g. `quirk.v2.v2.py` for `quirk.v2.py`
    * fixed Python editor "Show in system explorer" function so that it does not stumble over non-standard character in path name
    * fixed the line number in the error message issued by Python interpreter so it matches with the line number in editor
    * fixed the bogus Python console error message "clear()" after running first script
    * fixed the module tree to not rebuild itself twice per selection change
    * fixed memory leak in module tree model which gets used (among other) in grouping content info
    * fixed `GuiApi.selectGate`, `selectNet` and `selectModule` with `clear_current_selection` set, which is the default, keeping the previous selection
    * fixed `GuiApi.getSelectedModules` and `getSelectedItems` not tying the returned modules to the netlist
    * fixed tooltip `dragTest` being shown whenever dragging gates in the graph view
    * fixed use of iterator in comparison algorithm so that sort does not crash upon empty strings
    * fixed sorting the groupings table, which compared all columns as text, sorting colors by their hex code; IDs are now compared as numbers and colors by hue, saturation, and value
    * removed a leftover debug output that printed every search string of the log widget to stdout
    * fixed the option to copy the gate library into the project directory in the netlist import dialog staying enabled when the gate library is detected automatically, in which case there is no file to copy and the option had no effect
    * fixed action enable behavior in View Manager when deleting an entry
    * fixed the Python editor highlighting a `#` inside a string as the start of a comment, and a `"""` or `'''` inside a comment as the start of a multi-line string
    * fixed the Python editor ending a highlighted string at an escaped quote, so `"a \" b"` and `'it\'s'` are now highlighted as one string
    * fixed the Python console commands `help()` and `license()` which were disabled by historic reasons
    * fixed the Python console not showing a new prompt after an empty line or after `quit()`, `help()` and `license()`, so that the next [Enter] switched to the `...` prompt and added an invisible entry to the history
    * fixed the Python console getting stuck at the `...` prompt after a line that could not be parsed, since the parse error was never cleared
    * fixed memory leak when checking whether a Python console command is complete
    * added [Esc] key to discard a multi-line statement at the `...` prompt of the Python console
    * added [Ctrl+C] to the Python console to abort a running command or, when nothing is selected, to discard the line typed so far, as in a terminal
    * added automatic indentation to the Python console: a new line inside a multi-line statement keeps the indentation of the previous line and goes one level deeper after a line ending with `:`, [Backspace] removes one level of indentation at once
    * changed the Python console to indent with four spaces instead of a tab, also for code that is pasted or recalled from the history, so that indentation from different sources no longer clashes
    * changed the Python console to accept several statements pasted at once, as an alternative to the Python editor for pasted snippets that do not need editing
    * fixed the Python console switching to the `...` prompt after a line with a syntax error instead of reporting the error right away
    * fixed the Python console not executing a multi-line statement when the final empty line still contained indentation
* Examples
  * updated the example projects to ship exact copies of the current gate libraries, whose copies predated the corrected pin types of `lsi_10k.hgl`, the flip-flop `INIT` parameters of `example_library.hgl`, and the parameters and multi-output LUTs of `XILINX_UNISIM.hgl`, and to store the gate library and netlist paths of `fsm.hal`, `simple_alu.hal`, `toy_cipher.hal` and `uart.hal` relative to the project
  * fixed the HAWKEYE script of the `crypto_trojan` example, which still called the functions replaced by `CipherCandidate` and failed on its first call
* Build and dependencies
  * changed the GUI from Qt 5 to Qt 6
  * updated the vendored QuaZip from 1.3 to 1.5 as part of the move to Qt 6
  * added the Graphviz development libraries used by the DOT viewer to the build dependencies
  * added support for Ubuntu 26.04, which is now built and tested in CI next to 22.04, 24.04 and macOS
  * fixed `install_dependencies.sh` on macOS writing the Homebrew prefix into the shell configuration as the unexpanded text
  * fixed the documentation build: Sphinx is now run through the Python interpreter that `hal_py` is linked against
  * fixed the Python API documentation of the `boolean_influence`, `dataflow` and `module_identification` plugins, whose pages were empty, and added the missing pages for `AsyncSetResetBehavior`, `MACComponent`, `LogManager`, `ProjectDirectory`, the base pin classes and the logging functions
  * fixed the C++ API documentation leaving out 17 plugins and whole classes that Doxygen lost to the unexpanded `Q_DECLARE_METATYPE` and `__attribute__` macros
  * updated the vendored igraph dependency from 0.10.12 to 1.0.1 and ported the graph algorithm and HAWKEYE plugins to the igraph 1.0 API
  * fixed the Qt6 fallback on macOS, which pointed to a Qt5 installation (`qt@5`); if `Qt6_DIR` is not given, the Qt6 installed by Homebrew is used
  * changed `install_dependencies.sh` to add Homebrew's `llvm` to `PATH` instead of `llvm@14`, matching the `Brewfile`

## [4.5.0](v4.5.0) - 2025-09-23 12:00:00+02:00 (urgency: medium)
* plugins
  * simulation
    * added simulation engine property `timeout_after_sec`
    * fixed load simulation input data from previous simulation in setup wizard
    * changed selection behavior in load simulation results allowing a range selection with single click
    * fixed bug in load simulation data for selected nets in graph view
    * fixed bug in external tool (saleae) to export waveform data resulting from simulation
    * changed waveform event handling so that duplicate events get blocked
    * changed waveform group value evaluation policy, first = MSB ... last = LSB 
  * extended the `module_identification` plugin 
    * added the type `addition_offset` that can detect an addition of inputs with an added constant offset
    * added the type `constant_multiplication_offset` that can detect constant multiplication with an added constant offset
    * added a more human readable description of identified functionaliyt to the data container of created modules
    * fixed segfault that occurs when the plugin tries to construct an operand with size 1
  * extended the `resynthesis` plugin
    * added an additional search step for a required `yosys` binary, that also searches locations in the `PATH` environment variable of the user
  * updated `gate_libraries` plugin
    * updated the hgl format version for the provided `.hgl` libraries and added the `ordered` attribute to all pin groups, which defaults to false
  * added scrollbar in `logic evaluator` plugin
  * added `dataflow::Result::create_modules` function that takes nothing but group IDs for easier module creation
  * added feature to import precompiled binary plugins in GUI plugin manager
  * added switch to GUI plugin manager to activate/deactivate menu contribution for plugin
* build process
  * fixed `make install` by updating RPATH on installation
  * fixed required minimum cmake version, demanding at least version 3.5
  * added build support for RedHat Enterprise Linux
  * fixed `netlist_preprocessing` build dependencies
* pin groups
  * added getter for lowest and highest index of pin group
  * added column for pin index in GUI module pin tree
  * added features to pin group context menu (change type, toggle ascending/descending)
  * fixed GUI undo function for group delete
  * changed GUI module pin tree drag'n drop behavior, allow drop pin(-group) on pin
  * changed policy when creating new pin groups, default is now descending
* gate library manager
  * added browser to list all gate types from gate library and show details for selected type
  * added wizard to create new gate types or modify existing ones
  * added wizard pages for each functional component to define gate type
  * added graphic view to preview an instance of selected or created gate type
* python
  * added python bindings `gui.View` for management of graph view contexts and directories
  * added a python binding that allows to create a `BooleanFunction` from a list of `Nodes`
  * added a python binding that allows simplifying a `hal.BooleanFunction` with simplifiaction rules for `z3` expressions  
  * added drag'n drop feature to drop elements from module tree in python editor thus generating code to access element
* miscellaneous
  * added user setting to suppress layout rendering upon change of module name, type, or color
  * fixed availability of "save as" so that does not required modifications to be enabaled
  * added warning message upon attempt to export project without saving recent modifications
  * added example project that comprises a AES encryption netlist with hardware trojan
  * added feature to unzip and open hal project by dropping zipped file on welcome screen
  * added `get_shortest_path` overload to find shortest path from gate to module successor/predecessor
  * fixed left/right arrow navigation issues when starting from selected net
  * fixed bug in node placement via GUI API
  * fixed bug in net junction routing
  * changed and unified context menus for all widgets related to netlist elements
  * added `Utilities` (plugin- or gate library management) and `Plugins` (callable actions from plugins) to main menu
  * fixed module colors not updating on creation of modules with previously used ids
  * changed the naming convention of ununsed signals in the verilog writer to include an index
  * added feature to `BooleanFunctionDecorator` that allows substituting of net variables to single bit extracts of pin groups
  * added shift and rotate operations to the constant propagation for simplification 
  * added `get_shortest_path` and `get_shortest_path_distance` to the NetlistTraversalDecorator
  * added interactive hal screenshot to documentation wiki

## [4.4.1](v4.4.1) - 2024-07-29 14:21:42+02:00 (urgency: medium)
* fixed `hal_py.GateLibrary.gate_types` pybind
* fixed `hal_py.NetlistFactory.load_netlist` pybind
* plugins
  * updated `bitorder_propagation_plugin`
    * added functionality to export collected bitorder information as a `.json` file to use external tools for propgating and solving conflicts, like SMT solvers 

## [4.4.0](v4.4.0) - 2024-07-19 15:55:24+02:00 (urgency: medium)
* **WARNING:** this release breaks the API of the `boolean_influence` and `bitorder_propagation` plugin
* **WARNING:** this release contains many new unstable plugin APIs that will likely change in the future
* plugins
  * updated `boolean_influence` plugin
    * changed API so that no instance of the plugin needs to be created anymore to apply its algorithms
    * file structure and namespace clean up
  * added `resynthesis` plugin
    * moved `decompose_gate` and `decompose_gates_of_type` from `netlist_preprocessing` plugin and slightly changed their API
    * added functions for logic re-synthesis that write out parts of the current netlist and call Yosys as an open-source synthesizer to produce a new gate-level netlist based on a user-defined gate library
  * changed `bitorder_propagation` plugin
    * changed API so that no instance of the plugin needs to be created anymore to apply its algorithms
    * changed propagation logic for better results
  * updated `z3_utils`plugin
    * general code and file structure clean up as well as more documentation
    * added comprehensive simplification logic that is able to simplify `z3::expr` using an extended rule set as the simplification of `hal::BooleanFunction`
  * added `module_identification` plugin 
    * allows a user to automatically search for arithmetic structures in the netlist
  * added `sequential_symbolic_execution` plugin
    * allows the user to perform symbolic execution over mulitple cycles including sequential elements
  * added first rudimentary version of `genlib_writer` that allows to write the combinational gates of a gate library in genlib format which is required for resynthesis.
* core
  * decorators
    * added `NetlistModificationDecorator::add_vcc/gnd_nets()` to create ground and power nets for netlists that do not have a ground/power net already
  * added `SMT::Solver::query_local()` variant that directly takes an SMT representation of a Solver query
  * added `Netlist::get_gnd/vcc_nets()` to get all global ground and power nets
* deps
    * added `json.hpp` from nlohmann to deps to offer a light weight json api
    * adapted cmake to consider the correct flags when finding and linking against the new version of Bitwuzla
* miscellaneous
  * added logic evaluator plugin
  * added backward compatibility for view management
  * slightly improved symbolic execution engine
  * added a version of `netlist_factory::load_netlist` that takes a path to a netlist file as well as a pointer to a gate library
  * added `use_net_variables` parameter to `Gate::get_resolved_boolean_function` to choose whether to use input pins or nets as variable names
  * added `utils::get_unique_temp_directory`
  * added `base` parameter to `utils::wrapped_stoull` and `utils::wrapped_stoul`
  * added `all_global_io` parameter to `SubgraphNetlistDecorator::copy_subgraph_netlist` to configure labeling of global inputs and outputs
  * added datatype `ExistingFile` to plugin parameter 
  * added helper gate libraries needed for resynthesis; this is a dirty hack, expect more changes later
  * changed MUX data input and output pins in all gate libraries to `PinType::data`
* bugfixes
  * fixed incompatibility between shipped zlib and QuaZip libraries
  * fixed a bug when checking whether one Boolean function is just a negated version of another one during symbolic execution
  * fixed bugs related to the Boolean function SLICE operation 
  * fixed VCD writer of `netlist_simulation_controller` plugin
  * fixed handling of const `0` and `1` nets in `verilog_parser`, `vhdl_parser`, and `verilog_writer` plugins
  * fixed layout bug which occured when leftmost node had no inputs
  * fixed missing sort indicator when sorting entries in `Views` widget
  * fixed bug loading simulation data by cleaning map before loading controller from project
  * fixed bug that occured when trying to generate the Boolean influence for a constant Boolean function  

## [4.3.0](v4.3.0) - 2024-07-02 13:42:55+02:00 (urgency: medium)
* **WARNING:** this release breaks compatibility with Ubuntu 20.04 LTS
* **WARNING:** this release breaks the API of the `graph_algorithm`, `dataflow`, and `xilinx_toolbox` plugins
* GUI
  * refactored module widget
    * added option to show gate content for each module
    * added option to show interior nets for each module
    * added `Isolate in new view` feature for nets
    * added button to expand or collapse all tree items
    * added delete module action and shortcut
    * added entries for context menu
    * adapted appearance for menu content tree, selection details tree, grouping content tree (same model for all)
  * refactored view widget
    * changed appearance from tabular view to tree view
    * added 'directory' elements to organize and manage groups of views
    * added drag'n drop feature allowing to relocate views or directories to another branch in the tree
    * added column for view ID
    * added functions to Python GUI API to create, modify and delete views and directories
    * added UNDO functionality for create/delete view and directory actions
    * fixed sort-by-column feature. The tree is not sorted at program start thus showing elements in 'natural' order.
  * refactored search bar
    * changed appearance of search bar to be more intuitive
    * added menu for extended options - e.g. option to search in selected columns only
    * added search history
    * added filter proxy class for trees and tables increasing the search performance
  * refactored layouter module
    * switched to multithreaded algorithm
    * boosted performance by using classes with faster memory access
    * removed layouter code used prior to version 3.1.0 - thus removing the setting option to use that code
    * added setting option to dump junction layout input data for experts to debug in case of layout errors
* plugins
  * added `hawkeye` plugin for the detection of symmetric cryptographic implementations in gate-level netlists
    * see publication `HAWKEYE - Recovering Symmetric Cryptography From Hardware Circuits` at CRYPTO'24 for details
  * changed `graph_algorithm` plugin
    * updated the igraph dependency shipped with HAL
    * graph corresponding to a netlist is now encapsulated within an `NetlistGraph` object that allows easy interaction with the graph
    * added new functions for computing neighborhoods, shortest paths, subgraphs, and (strongly) connected components
    * changed the API to facilitate for the aforementioned changes and made everything accessible via Python
  * changed `dataflow_analysis` plugin
    * can now operate on arbitrary, user-defined gate types, not only FFs 
    * user can now specify the pin types to be considered as control pins
    * can now take known registers and other known word-level structures into account during analysis
    * changed the API to facilitate for the aforementioned changes
  * changed `netlist_simulator_controller` plugin
    * added feature to VCD parser: removal of leading backslash and trailing whitespace from waveform name
    * added converter for net names which don't qualify as C++ variable name
    * extended maximum line with the CSV parser can handle
    * changed warning messages for waveform parsing and made them more specific
    * changed policy toward 'dangling' wires, they are no longer ignored but considered as global inputs or outputs
  * changed `waveform_viewer` plugin
    * added GUI wizard to structure input steps when launching a new simulation
    * added table widget to enter engine parameter
    * added table widget to enter simulation input data
    * added viewer to show output of simulation process while running
    * added algorithm to identify simulated pin groups and bundle apropriate waveform to groups
  * changed `xilinx_toolbox` plugin
    * added `split_shift_registers` function to split `SRL16E` gates into multiple flip-flops
    * changed Python bindings for better usability
* core
  * pin (groups)
    * added optional flag to determine whether a pin group has an inherent order (defaults to `false`)
    * added `GateType::delete_pin_group` and `GateType::assign_pin_to_group` to enable more operations on pin groups of gate pins
    * added parameter `force_name` to enforce pin (group) renaming to `Module::set_pin_name`, `Module::set_pin_group_name`, `Module::create_pin`, and `Module::create_pin_group`
    * added pin types `status`, `error`, `error_detection`, `done`, and `control`
    * added qualifier for module `pin_changed` core events telling receiver details about the recent modification
    * added event scope and stacking classes so that module `pin_changed` events can be collected and prioritized
    * added specific GUI handler for every module `pin_changed` event thus replacing the reload-entire-pingroup-tree policy
    * added class `ActionPingroup` so that UNDO function works for all pin / pin group actions issued from GUI
  * decorators
    * added `NetlistTraversalDecorator` to ease exploration of a netlist
      * added `get_next_matching_gates` to get successor/predecessor gates matching a certain condition
      * added `get_next_matching_gates_until` to get successor/predecessor gates until a certain condition is fulfilled
      * added `get_next_matching_gates_until_depth` to get successor/predecessor gates up to a certain depth
      * added `get_next_sequential_gates` and `get_next_sequential_gates_map` to get the next layer of sequential successors/predecessors
      * added `get_next_combinational_gates` to get all combinational gates until the next non-combinational gates are reached
* miscellaneous
  * added support for Ubuntu 24.04 LTS
  * added INIT field declaration to FF-gate-types in example library
  * added drag'n drop feature allowing to move several nodes in graph view at same time
  * added GUI PluginParameter type `ComboBox` for parameters that can be requested from plugin
  * added GUI PluginParameter types `Module` and `Gated` for parameters that can be requested from plugin
  * added `Show content` button to `Groupings` widget to show content of grouping as a list
  * added flag which Python editor tab is active when serializing project
  * added extended gate library picker when importing a netlist
  * added keyboard shortcut for delete-item action from toolbar
  * added gate type properties `fifo` and `shift_register`
  * added optional filter to `Net::get_num_of_sources` and `Net::get_num_of_destinations`
  * added function `unify_ff_outputs` to netlist preprocessing plugin
  * added function `replace_gate_type` to gate library
  * changed supported input file formats for import from hard coded list to list provided by loadable parser plugins
  * changed behavior of import netlist dialog, suggest only non-existing directory names and loop until an acceptable name was entered
  * changed appearance and behavior of import project dialog, make sure existing hal projects don't get overwritten
  * changed installation script policy to install Python packages (omit 'pip install' which would need virtual environment)
  * removed hard coded path names from CI MacOS workflow script
  * deprecated many functions in `netlist_utils` as they have been moved somewhere else
* bugfixes
  * fixed saleae input data reader which gets linked into external Verilator simulation code
  * fixed waveform viewer: opening old results will no longer generate the same view twice
  * fixed waveform viewer: opening old results will by now also update waveform time axis
  * fixed colors in Python Console when switching between color schemes
  * fixed pybind of `Module::get_gates`
  * fixed Python script execution abort button disappearing when switching tabs
  * fixed Python interpreter crash due to release of GIL semaphore before cleanup is done
  * fixed segfault when deleting a module for which an exclusive view exists
  * fixed not loading all plugins if the GUI is not in control
  * fixed Verilog writer not being a dependency of Verilator plugin
  * fixed order of pins within pin groups not being properly handled for modules and gate types
  * fixed netlist parsers assigning gate pins in wrong order (compensated by the bug above, imported netlists were still correct)
  * fixed wrong order of pins within pin groups in provided gate libraries
  * fixed format string handling of enums in log outputs
  * fixed restoring user assigned module colors from project file
  * fixed no scrollbar shown in `Data` tab of `Selection Details` widget
  * fixed declaration of FF-gate type in example gate library
  * fixed error which could cause crashes in do-not-render-layout-until-complex-operation-finished algorithm
  * fixed wrong placements of nodes in view by XML-macro (might even crash)
  * fixed problems in GUI plugin management caused by addressing plugins by absolute path
  * fixed several bugs related to moving node boxes in GUI by drag'n'drop
  * fixed several bugs in automated tests, eliminate cases which produce non-deterministic results

## [4.2.0](v4.2.0) - 2023-05-24 10:02:04-07:00 (urgency: medium)
* GUI plugin manager
  * **WARNING:** modified plugin core API - reduced number of base classes and instead added extension components
  * added overview of loaded plugins and their features
  * added interactive buttons to load and unload plugins
  * added feature to load plugin automatically if needed for file parsing
  * prevent unloading of plugin if it is needed as a dependency of another plugin
  * changed plugin load policy to have only mandatory or user required plugins loaded at startup
* Boolean functions
  * added `BooleanFunction::substitute(const std::map<std::string, std::string>&)` to substitute multiple variable names at once
  * changed `BooleanFunction::get_constant_value` to return `std::vector<BooleanFunction::Value>`, thereby removing the 64-bit limit
  * added `BooleanFunction::Node::get_constant_value`, `BooleanFunction::Node::get_index_value`, and `BooleanFunction::Node::get_variable_name`
  * added `BooleanFunction::get_constant_value_u64` and `BooleanFunction::Node::get_constant_value_u64` to retrieve the constant value as `u64` if it comprises less than 64-bit
  * added `BooleanFunction::has_constant_value(const std::vector<BooleanFunction::Value>&)` and `BooleanFunction::Node::has_constant_value(const std::vector<BooleanFunction::Value>&)`
  * added `BooleanFunction::algebraic_printer` as an alternative printer for `BooleanFunction::to_string` to print a Boolean function in algebraic form
  * added shift and rotate operators `Shl`, `Lshr`, `Ashr`, `Rol`, and `Ror`
* plugins
  * `boolean_influence`
    * added deterministic variants of all Boolean influence functions that shall be used for Boolean functions with only few input variables
    * added additional parameters for more control to the subcircuit and gate variants of `get_boolean_influence`
  * `netlist_preprocessing`
    * added `decompose_gates_of_type` and `decompose_gate` that decompose combinational logic gates into basic gate types
    * added `parse_def_file` to parse a Design Exchange Format file that contains placement information
    * `simplify_lut_inits` now annotates the original init string into the data container
  * `verilog_parser`
    * added annotation of all net names that where merged during parsing in the data container
    * added implicit wire declarations for assign statements
    * changed the behavior of the parser when flattening a netlist and generating new unique names (instead of appending an index we now add a prefix containing the names of parent modules)
  * `z3_utils`
    * added `compare_netlists` function that functionally compares two netlists that only differ in their combinational logic
    * removed class `z3Wrapper`
    * renamed `to_z3` to `from_bf` and added support for missing node types
    * renamed `to_hal` to `to_bf` and added support for missing node types
    * changed `to_cpp` to output only the C++ code implementing the Boolean function and nothing more
  * `dataflow_analysis`
    * added API to interact with dataflow analysis results from C++ and Python
    * added automatic creation of pin groups for data and control pins of register modules
    * added parameter to only write or retrieve information on certain register groups
    * deprecated `plugin_dataflow::execute` as its functionality is now split between `dataflow::analyze` and the members of `dataflow::Result`
    * removed file writes if not explicitly called by user
  * `netlist_simulation_controller`
    * added versions of `add_waveform_group` taking a module pin group as input
    * added versions of `set_input` taking a `WaveData` object, vectors of nets and values, a `WaveDataGroup` and a vector of values, and a module pin group and a vector of values as input
  * `solve_fsm`
    * changed both versions of fsm_solving to now not only consider data inputs of the state register, but also synchronous control signals.
  * `xilinx_toolbox`
    * added the first version of the xilinx_toolbox plugin that provides functionality especially fitted to xilinx fpga netlists
* decorators
  * added `NetlistModificationDecorator`
    * added `delete_modules` to delete all (or a filtered subset of) the modules in a netlist
    * moved `replace_gate` from `netlist_utils`, now returns pointer to replacement gate
    * added `connect_gates` to connect two gates at the specified pins via a new or already existing net
    * added `connect_nets` to merge two nets into one, thereby connecting them
  * `BooleanFunctionDecorator`
    * added a version of `get_boolean_function_from` that takes a module pin group as input
* selection details widget
  * added `Focus item in graph view` to several context menus
  * added `Isolate in new view` to gate/module related context menus
  * changed `Isolate in new view` policy for modules: open exclusive module view if such a view already exists
  * improved drag&drop functionality to move module pins and merge module pin groups
* miscellaneous
  * added `Gate::get_modules` to recursively get all modules that contain the gate by traversing the module hierarchy
  * added `Net::is_a_source(const Gate*)` and `Net::is_a_destination(const Gate*)` that check whether a gate is a source/destination independent of the gate pin
  * added `PinGroup<T>::contains_pin` to check whether a pin is part of the respective gate or module pin group
  * added overloaded version of `deserialize_netlist` that takes a gate library, thereby overruling the gate library path in the .hal file
  * added `utils::wrapped_stoull` and `utils::wrapped_stoul` that wrap the standard string to integer conversion and use `hal::Result<>` for error handlung instead of exceptions
  * added utility function `is_valid_enum` to check whether the string representation of an enum value is valid.
  * added serialization of physical gate positions (non-negative integer)
  * added keyboard shortcuts for fold, unfold, and remove from view
  * added `filter` parameter to `get_fan_[in/out]_[nets/endpoints]`
  * added pyBinds for the `LogManager` class
  * added pyBinds for the `ProjectDirectory` class
  * added `Module::move_pin_group` to change the order of pin groups of a module
  * changed abort being more responsive when aborting layouting of large views
  * changed and improved color scheme for light style
  * changed labels on HAL startup screen to better resemble the new project structure
  * removed toolbox from groupings widget
* bugfixes
  * fixed build from tarball
  * fixed minor navigation bugs on settings page
  * fixed missing Python bindings for `GatePinGroup`
  * fixed `SolveFsmPlugin` not properly replacing power and ground nets in Boolean functions
  * fixed searchbar attempting time consuming search when there is no content to search
  * fixed some documentations of core functions
  * fixed igraph not building anymore by relaxing irgaph compiler options
  * fixed Python GUI API being unavailable at runtime
  * fixed nets without source or destination not being shown when unfolding the module they belong to in the selection details widget
  * fixed cmake failing to parse HAL version number from file
  * fixed pins and pin groups not being hashable in Python

## [4.1.0](v4.1.0) - 2023-03-08 16:57:06+01:00 (urgency: medium)
* selection details widget
  * module icons reflect module color
  * gate icons shape according to gate type
  * user setting to adjust size of or omit icon in upper right corner
* project import/export
  * added export feature: generate zipped project including external gate libraries and python source files
  * added import feature by extracting zipped project
  * added quazip library sources (deps) since recent distributions no longer link binary packages against qt5
* netlist parsers
  * added (limited) support for 'defparam' statements to Verilog parser
  * added support for pin assignments by order instead of name to Verilog and VHDL parser
* GUI comments
  * user can add comments to gates and modules to take notes on the reverse engineering progress
  * comments are shown in the graph view (as little notes on the gate/module boxes) and in the selection details widget
* plugin `netlist_preprocessing`
  * collection of utility functions preparing a raw netlist for further analysis
  * remove LUT fan-in endpoints that do not show up in the LUT's boolean function via `remove_unused_lut_inputs`
  * remove buffer gates via `remove_buffers`, also dynamically by analyzing Boolean function and connected inputs
  * remove redundant gates via `remove_redundant_logic`, i.e., gates of equal type with identical inputs
  * remove unconnected gates/nets via `remove_unconnected_gates` and `remove_unconnected_nets`
  * simplify LUT configuration strings based on constant inputs via `simplify_lut_inits`
* plugin `bitorder_propagation`
  * propagate a known order of input/output pins within module pin groups to other connected modules
* decorators
  * `BooleanFunctionDecorator`
    * substitute power and ground nets/pins by constant values in Boolean functions via `substitute_power_ground_nets` and `substitute_power_ground_pins`
    * get a concatenated Boolean function corresponding to a vector of nets or Boolean functions via get_boolean_function_from`
  * `BooleanFunctionNetDecorator`
    * get a unique Boolean function variable for a net via `get_boolean_variable` and `get_boolean_variable_name`
    * get the net corresponding to a unique Boolean function variable via `get_net_from`
    * get the net ID corresponding to a unique Boolean function variable via `get_net_id_from`
  * `SubgraphNetlistDecorator`
    * copy a subgraph of the netlist via `copy_subgraph_netlist`
    * get the Boolean function of a subgraph via `get_subgraph_function`
    * get the inputs to the Boolean function of a subgraph without computing the Boolean function via `get_subgraph_function_inputs`
* miscellaneous
  * added functions `get_pin_names`, `get_input_pins`, `get_input_pin_names`, `get_output_pins`, and `get_output_pin_names` to class `Module`
  * added function `BooleanFunction::get_truth_table_as_string` that returns the truth table of a Boolean function as a formatted string
  * added missing GND, VCC, and RAM gate types to the `ICE40ULTRA` gate library
  * added Python bindings for the HAL project manager
  * added new GUI dialog for creating an empty project (without providing a netlist)
  * changed all example netlists to be HAL projects
  * API cleanup for plugin `solve_fsm`
* bugfixes
  * fixed Verilog and VHDL parser ignoring pin order of modules
  * fixed order of module pins in Verilog writer
  * fixed some errors in the Python documentation
  * fixed pin types of `power` and `ground` gate types in various gate libraries
  * fixed spamming the log with messages related to module pins
  * fixed segfault that sometimes occurred when deleting a module
  * fixed saving absolute paths for Python files and not copying them to the new project folder when using `Save as...`
  * fixed some project manager bugs related to inaccessible files
  * fixed missing Python binding for `GateType::get_pin_groups`
  * fixed incorrect undo action for "fold parent module"
  * fixed some internal data structure of the Verilog and VHDL parsers not being cleared after each instantiation attempt
  * fixed wrong gate type properties for MUX gates in various gate libraries
  * fixed net and instance aliasing in VHDL and Verilog parser
  * fixed netlist parser bug related to unconnected module pins that are being directly assigned to another wire/signal in the module/entity body
  * fixed `get_pins` returning pins in wrong order if no filter is specified

## [4.0.1](v4.0.1) - 2022-10-24 15:33:15+02:00 (urgency: medium)
* **WARNING:** this release breaks multiple APIs, please make sure to adjust your code accordingly.
* project manager
  * added keeping all data belonging to a netlist in a single project directory
  * added import of Verilog and VHDL netlists as well as existing .hal files into new projects
  * added referencing all project files with relative filenames so that project can be ported to different location (whenever possible)
  * added CLI option `-p` to open existing project
  * changed CLI option `-i` import netlist to new project
* netlist simulation
  * added interactive waveform viewer to the HAL GUI
  * added new netlist simulation backend with out-of-the-box support for Verilator
  * added easy integration of additional simulation engines by writing respective wrapper functionality
  * added support for reading Saleae traces as simulation input to allow simulation on real-world inputs
  * added tools to list, dump, compare, and export simulation results directly from disk
  * added interaction between waveform viewer and GUI so that simulated net states can be visualized in netlist
  * deprecated custom HAL simulator, which is now only available for debugging purposes
* Boolean functions
  * added entirely new Boolean function architecture based on reverse Polish notation
  * added new SMT solver interface with out-of-the-box support for both z3 and Boolector
  * added custom symbolic execution engine
  * added improved Boolean function optimization based on ABC
* module and gate pins
  * added a new system for  gate and module pins, breaking all previously used APIs
  * added `GatePin` class to keep properties of gate pins stored within gate types
  * added `ModulePin` class to keep properties of module pins stored within modules
  * added `PinGroup` class to collect related pins in a dedicated container
  * added pin related interactions to GUI actions (undo and macro feature, log in crash dump)
* selection details widget
  * added tabs to unclutter the presented information
  * added more details on gate/module pins
  * added more details on LUT functionality
  * added options to edit properties such as names, types etc. whereever applicable
* running Python interpreter in background thread
  * added option to abort Python script execution from within the GUI
  * added support for `input` and `raw_input` functions for Python scripts to take input from the HAL Python console
  * added GUI widgets to query for strings, numbers, file names, modules, or gates from Python scripts
* python console and editor features
  * changed to using PEG instead of PyParser to parse whether statement is complete if python version >= 3.9
  * added automatically saving all Python editor tabs upon saving the entire project (even un-named tabs)
  * added timer to display abort button if Python console command runs for more than 5 seconds
* GateTypeProperty additions
  * changed gate type properties `carry`, `buffer`, `lut`, and `mux` to `c_carry`, `c_buffer`, `c_lut`, and `c_mux`
  * added new gate type properties such as `c_and`, `c_or`, ... to better represent combinational logic
  * added pin types `carry` and `sum` to better annotate pins of gate types with property `c_carry`, `c_half_adder`, or `c_full_adder`
  * added respective annotations to gate libraries shipped with HAL
* miscellaneous
  * added context menu entry to add any module or gate to cone view
  * added link feature between entry in module tree view and graphical view, e.g. renaming the module will also rename the view
  * added GUI API for plugins so that plugins can query for input parameter and execution can be triggered by push button
  * added `Gate::get_init_data` and `Gate::set_init_data` for simplified access to the INIT data of, e.g., LUT type gates
  * changed HGL gate library format to better support new gate pin features (backward compatible)
* bugfixes
  * fixed gate locations not being properly loaded from a gate's data fields
  * fixed multiple memory leaks
  * fixed rare segfault when adding gates to a module
  * fixed segfault when removing the last item from a view
  * fixed parsing of Liberty gate library attribute `clock`
  * fixed description of flip-flops and latches in all FPGA gate libraries

## [3.3.0](v3.3.0)- 2021-10-13 16:20:00+02:00 (urgency: medium)
* Serialize to and deserialize from hal project directory
  * Layouts from all views are saved and restored
  * Grouping names and colors are saved and restored
  * Command line option -p to open project added
  * Command line option -i revised, will now import netlist file
* added user action system to enable recording and reverting actions within the GUI
  * moved most GUI actions to the new user action system, including interactions with the graph view and view management
  * user actions can be recorded and exported as a macro file allowing easier debugging and crash reporting
  * recording of the user actions is automatically dumped on crash
  * users can now revert actions executed within the GUI
* rebuild the settings system from scratch to allow for easier integration of new settings
  * theme setting (and many others) can now be changed during the session
  * added a warning when attempting to assign a keybinding that is already in use
  * added incremental search for settings
  * added setting to enable/disable extra window to list all executed instances from UserAction
* added new `Move to module ...` dialog 
  * allows to create new module or select from existing modules
  * existing modules can be selected from a table, tree-view, or using a module picker within the graph view
  * enables searching for existing modules
  * added cursor to indicate that user is in module pick mode
* added successor / predecessor utilities to gate and module context menu
  * shortest path between two gates can be highlighted or added to current view 
  * predecessors or successors can be highlighted or added to the current view up to a user-specified depth
  * different grouping colors can be assigned depending on the distance from the origin
  * common predecessors or successors can be found and added to view
* improved layouter
  * omit repeated layouting during an ongoing activity
  * show progress bar during layouting
  * allow user to abort layouting
  * preserve graph view location of gate when moving it to new module
  * fixed routing errors for complex cable swaps
  * fixed multiple connections of a single net to the same gate not being shown properly
  * fixed incorrect placement of new gates and modules in cone view when navigating starting from a net
* added generic SMT solver interface.
  * added translation from `BooleanFunction` to SMT-LIB.
  * added `BooleanFunction::Node` data structure to extend functionality to generic ASTs.
  * added support for z3 and boolector SMT solvers.
  * added cpp-subprocess library to handle communication with SMT solver.
  * added Boost Spirit x3 library to generate grammar-based parser from SMT-LIB models to C++ data structures.
* improved handling of properties for special gate types such as LUTs and FFs.
  * properties that only apply to special gate types have been moved out of the `GateType` class and into a designated `GateTypeComponent`
  * added functions to retrieve a gate type's components based on some filter condition
  * added special components dealing with RAM properties
* improved netlist parsers
  * split VHDL and Verilog parsers into two independent plugins
  * netlist parsers now take the path to the netlist file as input instead of a `std::stringstream`
  * added support for `Z` and `X` assignments to Verilog and VHDL parsers
  * added `tri` as a synonym for `wire` to the Verilog parser
  * fixed netlist parsers assigning wrong order of inputs for some multi-bit signals
* improved netlist writers
  * netlist writers now take the output path as input instead of a `std::stringstream`
  * removed broken VHDL writer (will not be supported until further notice)
  * entirely new Verilog writer that respects module hierarchies
  * added GEXF netlist writer, e.g., for netlist analysis within Gephi
* expanded `netlist_utils`
  * added function `get_common_inputs` to get inputs that are common across multiple gates
  * added function `replace_gate` to replace a gate with an instance of another gate type
  * added function `get_gate_chain` and `get_complex_gate_chain` to find gates that are arranged in a chain
  * added function `get_shortest_path` to compute the shortest path between two gates
  * added function `get_next_gates` to get the predecessors or successors of a gate up to a user-specified depth
  * added function `get_partial_netlist` to export parts of a netlist as a netlist instance
* `dataflow_analysis` plugin
  * can now take groups of flip-flops as input that should not be touched during analysis
  * this is meant to aid the dataflow analysis by passing control registeres identified beforehand, which prevents them from being merged into the datapath
* new internal event system
  * binds event handlers to a netlist instance
  * facilitates listening to the events of selected netlists only
* improved search
  * all searchbars now come with options for "Exact Match" and "Case Sensitive" search, as well as a "Clear" button
  * added search icons to the Python editor and the module widget
  * disabled the search filter whenever the searchbar is not visible within a widget
* miscellaneous API changes and additions
  * added function `is_top_module` to class `Module` to determine whether a module is the top module
  * added function `get_nets` to class `Module` to get all nets that are connected to any of the gates or submodules of a module
  * added functions `is_gnd_net` and `is_vcc_net` to class `Net` to determine whether a net is connected to GND or VCC
  * added functions `operator==` and `operator!=` to classes `Netlist`, `Gate`, `Net`, `Module`, and `Endpoint`
  * added Python bindings for `netlist_serializer`
* miscellaneous GUI changes and additions
  * added `Save As...` option to save `.hal` files under a different name
  * added `Export ...` menu to export the netlist using any of the registered netlist writers
  * added `Remove from view` action to context menu for gates and modules
  * added context menu options to close multiple view tabs at once
  * added an indicator showing whether views have been modified
  * added HAL version number to the info shown in `About`
  * added `Fold parent module` option to module context menu
  * when trying to create a view for a module that is already associated with an (unchanged) view, the existing view is activated instead of creating a new view
* bugfixes
  * fixed selection details not being updated immediately when renaming or changing a type
  * fixed navigation bug where ports and nets did not match for modules
  * fixed list of navigation targets containing duplicates and/or loops
  * fixed drag'n'drop bug related to negative coordinates
  * fixed liberty parser aborting on unknown `pg_type`
  * fixed stylesheets
  * fixed improper handling of GND and VCC nets within the `solve_fsm` plugin
  * fixed module port names not being freed when reassigned a new name
  * fixed segfault when no VCC or GND gate is present within a netlist

## [3.2.6] - 2021-03-03 09:30:00+02:00 (urgency: medium)
* added support for multiple properties (formerly refered to as "base type") for a single instance of class `GateType`
  * renamed enum `GateType::BaseType` to `GateTypeProperty` and moved it out of class `GateType`
  * added function `has_property` to class `GateType`
  * changed function `get_base_type` of class `GateType` to `get_properties`
  * changed HGL gate libraries to support multiple properties
  * changed function `create_gate_type` of class `GateLibrary` to support multiple properties
* added `sequential`, `power`, `ground`, `buffer`, `mux`, and `carry` gate type properties to enum `GateTypeProperty`
* moved enums `PinType` and `PinDirection` from class `GateType` into global scope
* added `get_path` to `netlist_utils` to retrieve all gates on the predecessor/successor path from a start gate/net to gates of a specified property
* made `optimize_constants` of class `BooleanFunction` publicly accessible
* refined buffer removal in `netlist_utils::remove_buffers` to take constant `0` and `1` inputs into account
* added high-impedance state `Z` to class `BooleanFunction` and added basic support to `evaluate`
* cleaned up and refined some logger outputs and streamlined log channel names
* disabled extended logging again
* changes to `z3_utils` (WIP)
* fixed crash related to GraphicsScene destructor
* fixed overlapping gates in cone view (and subsequent segfault) by suppressing gate coordinates when adding to cone view
* fixed `get_gate_by_id` and `get_gates` of class `Netlist` returning only gates contained within one of its modules (causing a GUI crash upon deleting gates from a module)
* fixed nets of old module not updating when moving gate from one module to another

## [3.2.5] - 2021-01-29 13:15:00+02:00 (urgency: medium)
* **WARNING:** temporarily enabled extended logging (includes taking screenshots) for university course purposes. Note that no data leaves your machine unless you actively provide it to us.
* views get persisted to .halv file and are restored if the file is found on disk
* fixed bug in `boolean_influence` plugin causing problems on global inputs
* fixed gate and net details widget not showing full list of pins for large gates

## [3.2.4] - 2021-01-23 15:30:00+02:00 (urgency: medium)
* added plugin `boolean_influence` that enables calculation of the boolean influence for each FF depending on the predecessing FFs
* extended the `z3_utils` plugin with a `z3Wrapper` class, which holds exactly one `z3::expr` and the corresponding `z3::context`
* removed the code coverage checks from the macOS pipeline and added test command, so the macOS pipeline will work again properly
* fixed a bug in DANA, where sometimes the net names were output in the DANA results instead of the gate names

## [3.2.3] - 2021-01-18 18:30:00+02:00 (urgency: medium)
* fixed `z3_utils` plugin being disabled by default causing linking errors
* fixed `load_initial_values` and `load_initial_values_from_netlist` assigning values to potentially non-existing nets

## [3.2.2] - 2021-01-16 14:40:00+02:00 (urgency: medium)
* refactored gate library handling
  * separated gate library manager from gate library parser interface
  * added gate library writer interface to enable writing out gate library files
* extended and refactored gate library functionality
  * added `create_gate_type` to class `GateLibrary` to enable gate type creation from Python
  * added `mark_vcc_gate_type` and `mark_gnd_gate_type` to class `GateLibrary` to enable marking gate types as power or ground connections
  * added `get_gate_type_by_name` and `contains_gate_type_by_name` to class `GateLibrary`
  * added pin types and respective functions to `GateType` to enable assigning special-purpose pins
  * added `get_gate_library` to class `GateType`
  * added base types `ram`, `dsp`, and `io`
  * merged input and output pin groups to simplify pin group handling
  * removed `add_gate_type` function from class `GateLibrary`
  * removed `GateTypeSequential` and `GateTypeLut` classes and moved their functionality into class `GateType`
  * renamed some functions to have shorter and more understandable names
* added new gate library format: "HAL Gate Library" (HGL)
  * supports assignment of pin types to gate types
  * added parser for HGL (`.hgl`) files
  * added writer for HGL (`.hgl`) files
* refactored liberty gate library parser
  * added parsing of power and ground pins (`pg_pin`) to Liberty parser
* added more netlist utility functions
  * added `get_nets_at_pins` to retrieve nets that are connected to a vector of pins
  * added `remove_buffers` to remove buffer gates from a netlist
  * added `remove_unused_lut_endpoints` to remove unused LUT fan-in endpoints
  * added `rename_luts_according_to_function` to rename LUTs depending on the Boolean function they implement
* added `to_z3` to class `BooleanFunction` to translate a Boolean function into a z3 expression
* added **highly experimental** `solve_fsm` plugin for FSM verification using z3
* added `z3_utils` plugin to provide common z3 functions to all other plugins
* improved layouter uses location information from gate API
* switched from float gate coordinates to integer ones
* the netlist simulator VCD writer now optionally takes a set of target nets to write to VCD
* fixed `add_boolean_function` of class `Gate` assigning wrong functions to LUTs
* fixed wrong Python binding for property `gate_library` of class `Netlist`
* fixed netlist simulator segfaulting when an output pin of a FF remains unconnected
* fixed optimization of Boolean functions sometimes producing wrong or non-optimal results
* fixed `netlist_utils::get_subgraph_function` returning wrong results if input pins without relevance for the Boolean function remained unconnected
* fixed layouter not showing connections if things change within submodules by adding additional test whether removing or adding a gate/module requires context update

## [3.1.11] - 2021-01-03 11:35:00+02:00 (urgency: medium)
* added **highly experimental** way to close and reopen netlists at runtime
  * known issue: the Python context does not change properly between netlists
* added creation of backups for Python files created within the editor outside of the `.hal` file
* added user prompt when detecting Python file backups after a crash
* fixed crash when moving top module upward
* fixed module cache inconsistencies causing bad memory allocs in the GUI when deleting nets or endpoints

## [3.1.10] - 2020-12-18 14:00:00+02:00 (urgency: medium)
* added `SB_GB_IO`, `SB_GB`, `SB_I2C`, `SB_SPI`, `SB_HFOSC`, and `SB_LFOSC` gate types to `ICE40ULTRA` gate library
* added jumping to gates, nets, and modules from the selection details widget when double-clicking the respective item in the list or using the context menu
* added isolating gates and modules in new views from the selection details widget using the conext menu
* changed layouter to only be called after fully executing a Python script
* improved performance of selection details widget
* fixed layouter flaw that junctions could not be drawn if in- and outgoing wires were swapped
* fixed parsing of bit order for INIT strings in FPGA gate libraries
* fixed GUI segfaulting when deleting wires without unfolding the containing module
* fixed occasional null pointer exceptions on GUI startup
* fixed GUI listening to signals from netlists other than the one loaded within the GUI
* fixed graph view resizing when navigating using the arrow keys or the GUI API

## [3.1.9] - 2020-12-02 13:00:00+02:00 (urgency: medium)
* added `NetlistSimulator::load_initial_value_from_netlist` to load the initial value from the netlist
* changed `NetlistSimulator::load_initial_values` to load a user-specified value instead of reading it from the netlist
* fixed layouter not showing gates within modules for netlists with coordinates

## [3.1.8] - 2020-12-02 10:00:00+02:00 (urgency: medium)
* added optional placement of gates and modules according to COORDINATE info parsed from netlist file
* fixed bug in recently introduced placement according to parsed coordinates, map needs clear if unused
* fixed crash caused by NodeBoxes hash not completely emptied on clear
* fixed mistakes in `module` Python documentation
* fixed missing include in `graph_navigation_widget.cpp`
* fixed missing initialization in `NetlistSimulator::generate_vcd`
* fixed missing input label when separated net is connected to more than one port

## [3.1.7] - 2020-11-26 14:30:00+02:00 (urgency: medium)
* **WARNING:** the function signature of `netlist_utilities::get_subgraph_function` has changed
* added cycle detection to `netlist_utilities::get_subgraph_function` again
* added Lattice ICE gate library
* improved access to layout class NodeBox for GUI C++ developer
* improved Python plugin, added command line option `--python-script` and `--python-args`
* improved appearance and programmcode for arrow-key navigation
* removed all Boost and Kyoto references
* fixed crashes due to missing entries in coordinate system in views with unconnected boxes
* fixed crashes when navigating from global inputs connected to multiple boxes
* fixed bad alignment between net endpoint and port label for gates with ports not connected to nets
* fixed log output got incorrectly supressed in case command line arguments were solely directed at plugins
* fixed wrong layouting of endpoints in GUI in the presence of unconnected pins/ports
* fixed wrong calculation of minimum size of the dockbars
* fixed bottom dockbar not reappearing when dragging removing every widget from it

## [3.1.6] - 2020-11-22 19:30:00+02:00 (urgency: medium)
* added `netlist_utilities::get_subgraph_function` variants with and without cache
* added `netlist_utilities::get_next_sequential_gates` variants with and without cache
* added tests for `netlist_utilities::get_next_sequential_gates`
* added python bindings for gate_library_manager
* cleaned up `DataContainer`
* removed hidden internal cache from `netlist_utilities::get_subgraph_function`
* removed `netlist_utilities::get_subgraph_function` cycle detection due to unintended behavior
* fixed netlist parsers wrongly handling escapings within strings
* fixed `netlist_utilities::copy_netlist` did not copy `DataContainer` contents
* fixed netlist pybind handling of netlists that occasionally led to double-free segfaults
* fixed segfault in `BooleanFunction::from_string` when providing partial variable names

## [3.1.5] - 2020-11-16 14:30:00+02:00 (urgency: medium)
* fixed and expanded Python decorators for logging in study environment to additionally cover the GUI
* fixed infinite loop when renaming groupings using the GUI

## [3.1.4] - 2020-11-15 14:00:00+02:00 (urgency: medium)
* added tests for `netlist_utils`
* fixed crash when creating invalid module when using `netlist::create_module`
* fixed assigning nets instead of gates when copying netlist using `netlist_utils::copy_netlist`
* fixed `netlist_utils::copy_netlist` not copying port names
* fixed `netlist_utils::get_subgraph_function` crashing on unconnected input pin
* fixed infinite loop within `netlist_utils::get_subgraph_function` if the combinational logic contains a feedback path

## [3.1.3] - 2020-11-12 17:15:00+02:00 (urgency: medium)
* GUI code refactoring
* fix crash which occurs sometimes when invoking context menu from gate

## [3.1.2] - 2020-11-09 20:00:00+02:00 (urgency: medium)
* updated existing Python decorators and added new ones for the GUI API
* fix `get_subgraph_function` crashing when `output_net` is a nullptr

## [3.1.1] - 2020-11-05 16:18:00+02:00 (urgency: medium)
* fix bug that preventes module widget from showing the full tree in some instances
* fix missing cleaup of groupings when deleting gates, nets, or modules
* display Python Editor Widget by default, but hide its navigation bar
* do not display Log Widget by default anymore

## [3.1.0] - 2020-11-04 14:00:00+02:00 (urgency: medium)
* new (deterministic) layouter
  * tries to minimize wire length by placing connected gates closer to each other
  * combines multiple in-/outputs into one port if driven by the same net
  * cleaner overall appearance of the graph
* added Python tool to convert SkyWater gate libraries into a Liberty file that can be read by HAL
* fix bug with selection within grouping widget
* fix return code of GUI
* fixed problems when dragging around the docking bars of widgets
* Fix detect Library Path

## [3.0.2] - 2020-10-29 16:00:00+02:00 (urgency: medium)
* Focal Test Release 2

## [3.0.1] - 2020-10-29 13:00:00+02:00 (urgency: medium)
* Focal Test Release

## [3.0.0] - 2020-10-29 12:00:00+02:00 (urgency: medium)

### Added
* new selections details widget
  * hierarchical view of all items within the current selection
    * a single item can be selected within that view
    * selected item will be highlighted in a different color than the rest of the graph view selection
    * current selection can be moved to a module or grouping by using the respective buttons
  * details section
    * shows additional details for the item selected in the hierarchical view
    * sections can be collapsed and expanded
    * right-click context menu allows to copy strings or Python code to the clipboard and change module name, type, and port names
    * added number of gates, nets, and submodules to module details widget
* new view manager widget
  * now presented in a table view additionally containing information about the time of creation of the view
  * views can be sorted by name and date
* gate library improvements
  * support for gate types with multi-bit pins
  * clear identification of clock pins
* new netlist features
  * module types and named module ports (parsed from netlist or set by user)
  * support for multi-driven nets (i.e., nets with more than one source)
* groupings
  * an interactive container for gates, nets, and modules
  * new groupings widget within the GUI to control groupings
    * allows to be filtered and sorted
    * groupings can be added to the current selection
  * members of a grouping are shown in a dedicated color within the graph view
* new graph view features
  * Python GUI API to control the graph view
  * zoom level of graph view can now be controlled by shortcuts
* netlist utilities
  * added function to deep copy a netlist
  * added function to get the Boolean function of a subgraph
* state-of-the-art suite of benchmark netlists
* new simulator plugin
  * simulates (parts of) a netlist cycle accurate
  * can export to VCD
* added `clear_caches` to `Netlist`
* added `get_fan_in_endpoint`, `get_fan_out_endpoint`, `get_fan_in_endpoints` and `get_fan_out_endpoints` to class `Gate`

### CHANGED

* double-clicking module in module widget will open it in new view
* gate library manager now operates on file paths instead of library names
* liberty gate library parser now supports inout ports, clock statements and bus groups
* netlist parsers
  * VHDL and Verilog parser now use common intermediate structure for parsing
  * attribute parsing for Verilog parser
  * support for inout ports
* all parsers and writers have been moved into plugins
* code refactoring
  * "hal" namespace
  * TitleCase for classes
  * moved to std::filesystem internally
  * split Python API into multiple files
* massively expanded testing coverage
* the project is now affiliated with the Max Planck Institute for Security and Privacy
* reworked core ownership model
  * no more `shared_ptr`
  * clear ownership management via `unique_ptr` at necessary locations
  * instances passed via non-owning raw pointers
* updated/fixed the graph algorithms plugin by switching entirely to igraph
* Endpoints are now managed classes as well, owned by the respective nets and passed via pointers
* cleaned up the documentation in many parts of the core
* inverting a Boolean function is now done using `~` instead of `!`

### FIXED

* cone-view now works correctly for modules
* module widget selection is now more consistent with graph view
* inconsistencies with case insensitivity of the VHDL parser fixed
* delete option no longer shown for top module in right-click context menu
* some minor memory leaks in plugin management

### REMOVED

* list of nets and gates no longer present in module details widget

### DEPRECATED

* accessing the single source of a net is superseeded by accessing its source list to support multi-driven nets
* using `!`to invert a Boolean function

## [2.0.0] - 2019-12-19 22:00:00+02:00 (urgency: medium)
Note: This is an API breaking release.

* Heavily improved VHDL and Verilog parsers
* Updated CMake build system to use target-based configurations
* Changes to gate library system
  * Replaced BDDs with Boolean functions
  * Major changes to internal representation of gate types
  * Allows for differentiation between LUTs, flip-flops, latches and combinational gate types
  * Flip-flops and latches may now specify special sequential inputs such as enable, clock, set, and reset
  * Replaced JSON gate libraries with liberty files
* Simplified plugin system
* Included igraph library
* Major GUI revision
  * Added isolation view/cone view feature
  * New layouting system
  * Added support for hierarchization/modularization
* Tons of bug fixes and smaller issues ...

## [1.1.8] - 2019-09-19 14:23:59+02:00 (urgency: medium)

* Fix command line parsing
* Fix parse all_options from main
* Fixed set log option as command line parameter without stopping execution
* Fixed assign parsing for yosys verilog output

## [1.1.7] - 2019-08-26 10:41:58-04:00 (urgency: medium)

* Changed myself library to synopsys_nand_nor
* Fixed bug in bdd gen
* Added new gate library!
* Added python decorator to log function calls
* Changed question when hal file exists for better clarity
* Fixes #179. Parse yosys netlist correct. (#181)
* Set new vhdl parser as default, keep old one as fallback (#180)

## [1.1.6] - 2019-08-05 15:55:18+02:00 (urgency: medium)

* Fixed ubuntu ppa build

## [1.1.5] - 2019-08-05 15:14:35+02:00 (urgency: medium)

* Added uninstall target and fixed make/ninja install on linux with correct ldconfig settings
* Test/test update (#176)
* Fixed OpenMP build for macOS 2nd try
* Fixed cmake on macOS
* resetted utils to master
* resetted some files to master
* Update Dockerfile
* Update install_dependencies.sh
* Update Dockerfile
* modified dependencies to include igraph
* reset files from vhdl_modules_feature branch
* Update scan_ff.py
* added missing line in python script
* added new gate_library for scan_ff      - added gate decorator  - added json for library
* cleaned community_detection
* community_detection working with igraph_community_fastgreedy + printing and plotting results
* added nangate gate library
* minor fixes
* Fix documentation error
* removed bug in split function in utils; added file exists function
* fixed some shadow warnings
* added file_exists function to core::utils
* implemented graph plot + community fastgreedy algorithm
* openmp
* prepared community detection with igraph
* Updated brew file to include graph
* added igraph to cmake
* added igraph
* bug in hdl writer - backslashes are being removed
* fixxed naming for modules

## [1.1.4] - 2019-07-15 14:53:49+02:00 (urgency: medium)

* Remember py path for last 'saved as'
* Fix several bugs regarding file modified state
* Add file modified indicator
* Fix function call
* Remove unnecessary function parameters
* added missing includes
* Remove malformed whitespaces
* Remove global content manager artifacts
* Add python file modified indicator
* Deglobalize hal content manager
* Connect netlist watcher and file status manager
* Integrate global file status manager
* Add Quuid to python code editor
* Add global class to track modified files
* recent-files-items now keep track of their files and are removeable. This fixes issue #136
* Fix content manager integration
* Integrate content manager to previous solution
* Fix errors after master merge
* Add ability to reload pyscript if modified on disk

## [1.1.3] - 2019-07-03 10:10:12+02:00 (urgency: medium)

* Remember last opened path for python scripts
* Add multi file selection for python scripts

## [1.1.2] - 2019-06-27 14:21:03+02:00 (urgency: medium)

* Add hint to gate_libraries to README.md
* Changes to the global state can be handled via ContentManager

## [1.1.1] - 2019-06-27 14:21:03+02:00 (urgency: medium)

* Quickfix for Xilinx Simprim gate library

## [1.1.0] - 2019-06-27 12:28:36+02:00 (urgency: medium)

* Added Support for Xilinx Unisim gate library
* Added Support for Xilinx Simprim gate library
* Added Support for Synopsys 90nm gate library
* Added Support for GSCLIB 3.0 gate library
* Added Support for UMC 0.18 um gate library
* Added VHDL and Verilog parser fixes
* Fixeds issue #143
* Fixed static lint issues

## [1.0.24] - 2019-06-21 15:36:52+02:00 (urgency: medium)

* Testing new CI deployment

## [1.0.23] - 2019-06-21 10:36:36+02:00 (urgency: medium)

* Automated homebrew deployment
* Testing new CI deployment

## [1.0.22] - 2019-06-19 16:48:41+02:00 (urgency: medium)

* Fixed showing message box for error while opening file
* Fixed plugin generator for new EXPORT definition
* Fixed Visibility of shared Libraries (#121)
* Fixed bug in callback hook, optimized json output
* Added pybind for bdd evaluate
* Added python editor tabs in hal file manager
* Remove plugin manager callback hook while closing GUI. Fixes #88

## [1.0.21] - 2019-06-13 17:17:28+02:00 (urgency: medium)

* Fixes in python editor
* Fixes in core (Closes issue #98 and #96)

## [1.0.20] - 2019-06-06 11:56:36+02:00 (urgency: medium)

* Added python editor tabs to have multiple documents open at the same time

## [1.0.19] - 2019-05-30 21:45:18+02:00 (urgency: high)

* Remove dirty flag from genversion.py
* Remove kernel.h dependency in include/gate_decorator_system/decorators/gate_decorator_bdd.h for plugin repositoriese

## [1.0.18] - 2019-05-30 19:44:48+02:00 (urgency: high)

* Fix un-indent of single line failing on specific cursor positions
* fixed bug in parsers: added a GLOBAL_GND instead of a GLOBAL_VCC gate

## [1.0.17] - 2019-05-29 14:52:07+02:00 (urgency: medium)

* Fixed correct python binding of data container and added documentation for it. Closes #78
* Rename add_net and insert_gate to assign_net and assign_gate in module class. Closes #85
* Fix cursor position upon stdout and stderr text output
* Fix build instructions for macOS and import of OpenMP
* fixxed documentation
* added new features to gate_decorator_bdd:       - generate truth table  - evaluate bdd
* python context is no longer printed before each script execution
* Hardcode returns from python editor
* Display prompt before closing application
* Added first issue templates

## [1.0.16] - 2019-05-23 10:20:12+02:00 (urgency: high)

* Allow changing parent module (#84)
* navigation expands the file-name-index when gui starts (#83)
* Feature/selection history (#82)
* Move to spdlog 1.3.1 (#80)
* new tool for generating new plugins (#81)
* Fixed homebrew install command in README.md
* Fixes for out of source plugin builds

## [1.0.15] - 2019-05-16 14:42:58+02:00 (urgency: high)

* Fixed install include path of plugins
* Include information about homebrew tap in README.md

## [1.0.14] - 2019-05-16 10:41:27+02:00 (urgency: high)

* Fix install rpath on macOS
* Update genversion.py
* netlist creation now correctly fires module created event for topmodule
* Fix bad python binding for gates property of module
* Fix disabled arrow keys in navigation view

## [1.0.13] - 2019-05-13 12:53:46+02:00 (urgency: high)

* Fix auto-scrolling in the python editor
* Add indent/unindent for multi-line selections in python editor
* Fixed python shell to properly support global keyword

## [1.0.12] - 2019-05-13 12:53:46+02:00 (urgency: high)

* Fixed global and local in python context
* Cleanup .gitignore and .gitattributes
* Added .brew_home to .gitignore for homebrew builds
* Move from gitter to discord in README.md

## [1.0.11] - 2019-04-30 19:46:40+02:00 (urgency: high)

* Minor fixes

## [1.0.10] - 2019-04-30 19:46:40+02:00 (urgency: high)

* Add python editor save-as button and fix load/save logic (#55)
* Add shift-tab unindent in python editor (#51)
* fixed readme not showing screenshot
* updated readme, fixed gui log not showing multiple spaces, added python bindings for quine mccluskey plugin

## [1.0.8] - 2019-04-30 19:46:40+02:00 (urgency: high)

* Added plugin directory to include_directories

## [1.0.7] - 2019-04-30 16:12:10+02:00 (urgency: high)

* Added missing python defs
* Fixed misleading error message, fixed wrong module signal
* Fix graph_algorithm include

## [1.0.6] - 2019-04-29 18:52:10+02:00 (urgency: high)

* Added sunny theme
* Fixes plugin name for python import

## [1.0.5] - 2019-04-26 16:55:18+02:00 (urgency: high)

* GIT repo cleanup

## [1.0.4] - 2019-04-26 16:55:18+02:00 (urgency: high)

* Fixes GUI not start from package install again

## [1.0.3] - 2019-04-26 15:20:17+02:00 (urgency: high)

* Fixes GUI not start from package install

## [1.0.2] - 2019-04-26 01:38:17+02:00 (urgency: high)

* Fix in install buddy header again

## [1.0.1] - 2019-04-25 20:44:35+02:00 (urgency: high)

* Fix in install buddy header

## [1.0.0] - 2019-04-25 16:32:50+02:00 (urgency: low)

* Initial Release

[//]: # (Hyperlink section)
[Unreleased]: https://github.com/emsec/hal/compare/v3.2.6...HEAD
[3.2.6]: https://github.com/emsec/hal/compare/v3.2.5...v3.2.6
[3.2.5]: https://github.com/emsec/hal/compare/v3.2.4...v3.2.5
[3.2.4]: https://github.com/emsec/hal/compare/v3.2.3...v3.2.4
[3.2.3]: https://github.com/emsec/hal/compare/v3.2.2...v3.2.3
[3.2.2]: https://github.com/emsec/hal/compare/v3.1.11...v3.2.2
[3.1.11]: https://github.com/emsec/hal/compare/v3.1.10...v3.1.11
[3.1.10]: https://github.com/emsec/hal/compare/v3.1.9...v3.1.10
[3.1.9]: https://github.com/emsec/hal/compare/v3.1.8...v3.1.9
[3.1.8]: https://github.com/emsec/hal/compare/v3.1.7...v3.1.8
[3.1.7]: https://github.com/emsec/hal/compare/v3.1.6...v3.1.7
[3.1.6]: https://github.com/emsec/hal/compare/v3.1.5...v3.1.6
[3.1.5]: https://github.com/emsec/hal/compare/v3.1.4...v3.1.5
[3.1.4]: https://github.com/emsec/hal/compare/v3.1.3...v3.1.4
[3.1.3]: https://github.com/emsec/hal/compare/v3.1.2...v3.1.3
[3.1.2]: https://github.com/emsec/hal/compare/v3.1.1...v3.1.2
[3.1.1]: https://github.com/emsec/hal/compare/v3.1.0...v3.1.1
[3.1.0]: https://github.com/emsec/hal/compare/v3.0.2...v3.1.0
[3.0.2]: https://github.com/emsec/hal/compare/v3.0.1...v3.0.2
[3.0.1]: https://github.com/emsec/hal/compare/v3.0.0...v3.0.1
[3.0.0]: https://github.com/emsec/hal/compare/v2.0.0...v3.0.0
[2.0.0]: https://github.com/emsec/hal/compare/v1.1.8...v2.0.0
[1.1.8]: https://github.com/emsec/hal/compare/v1.1.7...v1.1.8
[1.1.7]: https://github.com/emsec/hal/compare/v1.1.6...v1.1.7
[1.1.6]: https://github.com/emsec/hal/compare/v1.1.5...v1.1.6
[1.1.5]: https://github.com/emsec/hal/compare/v1.1.4...v1.1.5
[1.1.4]: https://github.com/emsec/hal/compare/v1.1.3...v1.1.4
[1.1.3]: https://github.com/emsec/hal/compare/v1.1.2...v1.1.3
[1.1.2]: https://github.com/emsec/hal/compare/v1.1.1...v1.1.2
[1.1.1]: https://github.com/emsec/hal/compare/v1.1.0...v1.1.1
[1.1.0]: https://github.com/emsec/hal/compare/v1.0.8...v1.1.0
[1.0.24]: https://github.com/emsec/hal/compare/v1.0.23...v1.0.24
[1.0.23]: https://github.com/emsec/hal/compare/v1.0.22...v1.0.23
[1.0.22]: https://github.com/emsec/hal/compare/v1.0.21...v1.0.22
[1.0.21]: https://github.com/emsec/hal/compare/v1.0.20...v1.0.21
[1.0.20]: https://github.com/emsec/hal/compare/v1.0.19...v1.0.20
[1.0.19]: https://github.com/emsec/hal/compare/v1.0.18...v1.0.19
[1.0.18]: https://github.com/emsec/hal/compare/v1.0.17...v1.0.18
[1.0.17]: https://github.com/emsec/hal/compare/v1.0.16...v1.0.17
[1.0.16]: https://github.com/emsec/hal/compare/v1.0.15...v1.0.16
[1.0.15]: https://github.com/emsec/hal/compare/v1.0.14...v1.0.15
[1.0.14]: https://github.com/emsec/hal/compare/v1.0.13...v1.0.14
[1.0.13]: https://github.com/emsec/hal/compare/v1.0.12...v1.0.13
[1.0.12]: https://github.com/emsec/hal/compare/v1.0.11...v1.0.12
[1.0.11]: https://github.com/emsec/hal/compare/v1.0.10...v1.0.11
[1.0.10]: https://github.com/emsec/hal/compare/v1.0.8...v1.0.10
[1.0.8]: https://github.com/emsec/hal/compare/v1.0.7...v1.0.8
[1.0.7]: https://github.com/emsec/hal/compare/v1.0.6...v1.0.7
[1.0.6]: https://github.com/emsec/hal/compare/v1.0.5...v1.0.6
[1.0.5]: https://github.com/emsec/hal/compare/v1.0.4...v1.0.5
[1.0.4]: https://github.com/emsec/hal/compare/v1.0.3...v1.0.4
[1.0.3]: https://github.com/emsec/hal/compare/v1.0.2...v1.0.3
[1.0.2]: https://github.com/emsec/hal/compare/v1.0.1...v1.0.2
[1.0.1]: https://github.com/emsec/hal/compare/v1.0.0...v1.0.1
[1.0.0]: https://github.com/emsec/hal/releases/tag/v1.0.0
