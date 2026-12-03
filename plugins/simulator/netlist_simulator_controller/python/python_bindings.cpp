#include "hal_core/python_bindings/python_bindings.h"

#include "netlist_simulator_controller/netlist_simulator_controller.h"
#include "netlist_simulator_controller/plugin_netlist_simulator_controller.h"
#include "netlist_simulator_controller/simulation_engine.h"
#include "pybind11/operators.h"
#include "pybind11/pybind11.h"
#include "pybind11/stl.h"
#include "pybind11/stl_bind.h"

namespace py = pybind11;

namespace hal
{
#ifdef PYBIND11_MODULE
    PYBIND11_MODULE(netlist_simulator_controller, m)
    {
        m.doc() = "hal NetlistSimulatorControllerPlugin python bindings";
#else
    PYBIND11_PLUGIN(netlist_simulator_controller)
    {
        py::module m("netlist_simulator_controller", "hal NetlistSimulatorControllerPlugin python bindings");
#endif    // ifdef PYBIND11_MODULE

        py::enum_<NetlistSimulatorController::FilterInputFlag>(m, "FilterInputFlag", R"(Defines the filter of input file.)")
            .value("GlobalInputs", NetlistSimulatorController::GlobalInputs, R"(Read data only for global inputs.)")
            .value("PartialNetlist", NetlistSimulatorController::PartialNetlist, R"(Read data for partial netlist used in simulation.)")
            .value("CompleteNetlist", NetlistSimulatorController::CompleteNetlist, R"(Read data for all nets in netlist.)")
            .value("NoFilter", NetlistSimulatorController::NoFilter, R"(No filter, read entire input file.)")
            .export_values();

        py::class_<NetlistSimulatorControllerPlugin, RawPtrWrapper<NetlistSimulatorControllerPlugin>, BasePluginInterface>(m, "NetlistSimulatorControllerPlugin")
            .def_property_readonly("name", &NetlistSimulatorControllerPlugin::get_name, R"(
                The name of the plugin.

                :type: str
            )")

            .def("get_name", &NetlistSimulatorControllerPlugin::get_name, R"(
                Get the name of the plugin.

                :returns: The name of the plugin.
                :rtype: str
            )")

            .def_property_readonly("version", &NetlistSimulatorControllerPlugin::get_version, R"(
                The version of the plugin.

                :type: str
            )")

            .def("get_version", &NetlistSimulatorControllerPlugin::get_version, R"(
                Get the version of the plugin.

                :returns: The version of the plugin.
                :rtype: str
            )")

            .def("create_simulator_controller", &NetlistSimulatorControllerPlugin::create_simulator_controller, py::arg("name") = std::string(), py::arg("workdir") = std::string(), R"(
                Create a netlist simulation controller instance.

                :param str name: Optional name for new controller.
                :param str workdir: Working directory will be created at given location.
                :returns: The simulator controller instance.
                :rtype: netlist_simulator_controller.NetlistSimulatorController
            )")

            .def("restore_simulator_controller", &NetlistSimulatorControllerPlugin::restore_simulator_controller, py::arg("netlist"), py::arg("filename"), R"(
                Restore controller with waveform data from previous simulation.

                :param hal_py.Netlist netlist: The netlist the simulation was performed with.
                :param str filename: Full path and filename of 'netlist_simulator_controller.json'.
                :returns: The simulator controller instance.
                :rtype: netlist_simulator_controller.NetlistSimulatorController
            )")

            .def(
                "simulator_controller_by_id",
                [](const NetlistSimulatorControllerPlugin& self, u32 id) {
                    // The C++ function returns a std::shared_ptr with a no-op deleter: the controller stays owned by
                    // whoever created it, e.g. the waveform viewer. Returning that shared_ptr from the binding lets
                    // pybind11 move it into the std::unique_ptr holder of NetlistSimulatorController without any check,
                    // which makes Python a second owner that deletes the controller when the returned object is
                    // collected. Hand out a non-owning reference instead.
                    return self.simulator_controller_by_id(id).get();
                },
                py::arg("id"),
                py::return_value_policy::reference,
                R"(
                Get the netlist simulator controller with the given ID.

                The controller is not owned by the returned object: it stays with whoever created it, for instance the
                waveform viewer. Deleting the returned object does not delete the controller, and the object must not
                be used after the controller has been deleted, e.g., after its tab in the waveform viewer was closed.

                :param int id: The controller-ID.
                :returns: The controller, or ``None`` if there is no controller with that ID.
                :rtype: netlist_simulator_controller.NetlistSimulatorController or None
            )")

            // return_value_policy::reference is required: the default for returned pointers is take_ownership, which
            // would make Python the owner of every controller in the list.
            .def("get_simulator_controllers",
                 py::overload_cast<>(&NetlistSimulatorControllerPlugin::get_simulator_controllers, py::const_),
                 py::return_value_policy::reference,
                 R"(
                Get all netlist simulator controllers that currently exist, ordered by their IDs.

                The controllers are not owned by the returned objects, see ``simulator_controller_by_id``.

                :returns: A list of controllers.
                :rtype: list[netlist_simulator_controller.NetlistSimulatorController]
            )")

            .def("get_simulator_controllers",
                 py::overload_cast<const std::function<bool(const NetlistSimulatorController*)>&>(&NetlistSimulatorControllerPlugin::get_simulator_controllers, py::const_),
                 py::arg("filter"),
                 py::return_value_policy::reference,
                 R"(
                Get all netlist simulator controllers that currently exist, ordered by their IDs.
                The filter is evaluated on every controller such that the result only contains controllers matching the specified condition.

                Controller names are not unique, so look up a controller by the name shown on its waveform viewer tab like this::

                    pl_sim.get_simulator_controllers(lambda c: c.get_name() == "sim_controller2")

                The controllers are not owned by the returned objects, see ``simulator_controller_by_id``.

                :param lambda filter: Filter function to be evaluated on each controller.
                :returns: A list of controllers.
                :rtype: list[netlist_simulator_controller.NetlistSimulatorController]
            )");

        py::class_<NetlistSimulatorController>(m, "NetlistSimulatorController", R"(
           The controller instance owns all relevant simulation data like engine, input, resulting waveform and provides the API.
        )")
            .def("add_gates", &NetlistSimulatorController::add_gates, py::arg("gates"), R"(
                Add gates to the simulation set.
                Only elements in the simulation set are considered during simulation.

                :param list[hal_py.Gate] gates: The gates to add.
            )")

            .def("add_clock_frequency", &NetlistSimulatorController::add_clock_frequency, py::arg("clock_net"), py::arg("frequency"), py::arg("start_at_zero") = true, R"(
                Specify a net that carries the clock signal and set the clock frequency in hertz.

                :param hal_py.Net clock_net: The net that carries the clock signal.
                :param int frequency: The clock frequency in hertz.
                :param bool start_at_zero: Initial clock state is 0 if ``True``, 1 otherwise.
            )")

            .def("add_clock_period", &NetlistSimulatorController::add_clock_period, py::arg("clock_net"), py::arg("period"), py::arg("start_at_zero") = true, py::arg("duration") = 0, R"(
                Specify a net that carries the clock signal and set the clock period in picoseconds.

                :param hal_py.Net clock_net: The net that carries the clock signal.
                :param int period: The clock period from rising edge to rising edge in picoseconds.
                :param bool start_at_zero: Initial clock state is 0 if ``True``, 1 otherwise.
                :param int duration: Optional max time limit when showing clock in VCD viewer or editor
            )")

            .def("set_no_clock_used", &NetlistSimulatorController::set_no_clock_used, R"(
                 Prepare simulation where no net is defined as clock input.
            )")

            .def("get_gates", &NetlistSimulatorController::get_gates, R"(
                Get all gates that are in the simulation set.

                :returns: The name.
                :rtype: set[hal_py.Gate]
            )")

            .def("get_input_nets", &NetlistSimulatorController::get_input_nets, R"(
                Get all nets that are considered inputs, i.e., not driven by a gate in the simulation set or global inputs.

                :returns: The input nets.
                :rtype: list[hal_py.Net]
            )")

            .def("get_output_nets", &NetlistSimulatorController::get_output_nets, R"(
                Get all output nets of gates in the simulation set that have a destination outside of the set or that are global outputs.

                :returns: The output nets.
                :rtype: list[hal_py.Net]
            )")

            .def("get_max_simulated_time", &NetlistSimulatorController::get_max_simulated_time, R"(
                Get the last time covered by simulation. This is the last transition found in waveforms.
                :returns: Maximum of simulated time.
            )")

            .def("get_partial_netlist_nets", &NetlistSimulatorController::get_partial_netlist_nets, R"(
                Get all nets for partial netlist.

                :returns: The nets for partial netlist.
                :rtype: list[hal_py.Net]
            )")

            .def("add_waveform_group", py::overload_cast<const std::string&, const std::vector<Net*>&>(&NetlistSimulatorController::add_waveform_group), py::arg("name"), py::arg("nets"), R"(
                Add waveform group. Netlist must not be empty. The first net in the list is the most significant bit of the group value.

                :param str name: The waveform group name.
                :param List[hal_py.Net] nets: List of nets for the group.
                :return: ID of the new waveform group.
                :rtype: int
            )")

            .def("add_waveform_group", py::overload_cast<const PinGroup<ModulePin>*>(&NetlistSimulatorController::add_waveform_group), py::arg("pin_group"), R"(
                    Create a waveform group from the nets of a given module pin group.
                    The pins are taken in pin group order, so the pin at the start index of the group is the most significant bit: the lowest index for an ascending pin group, the highest index for a descending one.

                    :param hal_py.ModulePinGroup pin_group: The pin_group to create waveform group from.
                    :return: ID of the new waveform group.
                    :rtype: int
            )")

            .def("add_waveform_group", py::overload_cast<const Gate*, const PinGroup<GatePin>*>(&NetlistSimulatorController::add_waveform_group), py::arg("gate"), py::arg("pin_group"), R"(
                    Create a waveform group from the nets of a given gate pin group.
                    The pins are taken in pin group order, so the pin at the start index of the group is the most significant bit: the lowest index for an ascending pin group, the highest index for a descending one. Pins without a connected net and inout pins are skipped.

                    :param hal_py.Gate: The gate instance the pin_group belongs to.
                    :param hal_py.GatePinGroup pin_group: The pin_group to create waveform group from.
                    :return: ID of the new waveform group.
                    :rtype: int
            )")

            .def("add_waveform_group", py::overload_cast<const std::string&, const PinGroup<ModulePin>*>(&NetlistSimulatorController::add_waveform_group), py::arg("name"), py::arg("pin_group"), R"(
                Create a waveform group from the nets of a given module pin group.
                The pins are taken in pin group order, so the pin at the start index of the group is the most significant bit: the lowest index for an ascending pin group, the highest index for a descending one.

                :param str name: The name of the newly created waveform group.
                :param hal_py.ModulePinGroup pin_group: The pin_group to create waveform group from.
                :return: ID of the new waveform group.
                :rtype: int
            )")

            .def("add_boolean_expression_waveform", &NetlistSimulatorController::add_boolean_expression_waveform, py::arg("expression"), R"(
                Add waveform based on boolean expression.

                :param str expression: The boolean expression based on names of existing waveforms.
                :returns: ID of new boolean waveform.
                :rtype: int
            )")

            .def("add_boolean_accept_list_waveform", &NetlistSimulatorController::add_boolean_accept_list_waveform, py::arg("input_waves"), py::arg("accepted_combination"), R"(
                Add boolean waveform based on list of accepted combinations.

                :param list[netlist_simulator_controller.WaveData] input_waves: List of input waveforms.
                :param list[int] accept_combination: List of accepted combinations. Each combination is coded as binary integer value which is matched bitwise with value of input waveform.
                :returns: ID of new boolean waveform.
                :rtype: int
            )")

            .def("add_trigger_time", &NetlistSimulatorController::add_trigger_time, py::arg("trigger_waves"), py::arg("trigger_on_values"), R"(
                Add trigger time vector based on wave transitions.

                :param list[netlist_simulator_controller.WaveData] trigger_waves: The list of source waveform to generate trigger time.
                :param list[int] trigger_on_values: Optional list of values. Order of values must match order of waveform. Trigger will only be generated upon transition to value.
                :returns: ID of new trigger time.
                :rtype: int
            )")

            .def("remove_waveform_group", &NetlistSimulatorController::remove_waveform_group, py::arg("group_id"), R"(
                Remove waveform group identified by group ID. Waveform for nets will still be shown but they are not bundled.

                :param int group_id: The ID of waveform group to be removed.
            )")

            .def("set_input", py::overload_cast<const Net*, BooleanFunction::Value>(&NetlistSimulatorController::set_input), py::arg("net"), py::arg("value"), R"(
                Set the signal for a specific wire to control input signals between simulation cycles.

                :param hal_py.Net net: The net to set a signal value for.
                :param hal_py.BooleanFunction.Value value: The value to set.
            )")

            .def("set_input", py::overload_cast<WaveData*, BooleanFunction::Value>(&NetlistSimulatorController::set_input), py::arg("wd"), py::arg("value"), R"(
                Set the signal for a specific wire to control input signals between simulation cycles.

                :param hal_py.WaveData wd: WaveData object of the signal.
                :param hal_py.BooleanFunction.Value value: The value to set.
            )")

            .def("set_input", py::overload_cast<const std::vector<Net*>&, const std::vector<BooleanFunction::Value>&>(&NetlistSimulatorController::set_input), py::arg("nets"), py::arg("values"), R"(
                Set the signal for a group of nets to control input signals between simulation cycles.

                :param List[hal_py.Net] nets: The vector of nets.
                :param List[hal_py.BooleanFunction.Value] values: The values to set.
            )")

            .def("set_input", py::overload_cast<const WaveDataGroup*, const std::vector<BooleanFunction::Value>&>(&NetlistSimulatorController::set_input), py::arg("wdg"), py::arg("values"), R"(
                Set the signal for a specific WaveDataGroup to control input signals between simulation cycles.

                :param hal_py.WaveDataGroup wdg: The WaveDataGroup.
                :param List[hal_py.BooleanFunction.Value] values: The values to set.
            )")

            .def("set_input", py::overload_cast<const u32, const std::vector<BooleanFunction::Value>&>(&NetlistSimulatorController::set_input), py::arg("id"), py::arg("values"), R"(
                Set the signal for a specific WaveDataGroup to control input signals between simulation cycles.

                :param int id: ID of the WaveDataGroup.
                :param List[hal_py.BooleanFunction.Value] values: The values to set.
            )")

            .def("set_input",
                 py::overload_cast<const PinGroup<ModulePin>*, const std::vector<BooleanFunction::Value>&>(&NetlistSimulatorController::set_input),
                 py::arg("pin_group"),
                 py::arg("values"),
                 R"(
                Set the signals for a specific module pin group to control input signals between simulation cycles.

                :param hal_py.PinGroup[hal_py.ModulePin] pin_group: The module pin group.
                :param List[hal_py.BooleanFunction.Value] values: The values to set.
            )")

            .def("set_timeframe", &NetlistSimulatorController::set_timeframe, py::arg("tmin") = 0, py::arg("tmax") = 0, R"(
                Set timeframe for viewer.

                :param int tmin: Lower limit for time scale in wave viewer.
                :param int tmax: Upper limit for time scale in wave viewer.
            )")

            .def("get_engine_names", &NetlistSimulatorController::get_engine_names, R"(
                Get a list of registered simulation engines.

                :returns: A list of registered sim.
                :rtype: list[str]
             )")

            .def("get_name", &NetlistSimulatorController::get_name, R"(
                Get controller name.

                :returns: The name of the controller.
                :rtype: str
             )")

            .def("get_id", &NetlistSimulatorController::get_id, R"(
                Get unique controller id.

                :returns: The unique id of the controller.
                :rtype: int
             )")

            .def("get_results", &NetlistSimulatorController::get_results, R"(
                Get simulated data from engine, either from shared memory or from VCD file

                :returns: ``True`` on success, ``False`` otherwise
                :rtype: bool
             )")

            .def("create_simulation_engine", &NetlistSimulatorController::create_simulation_engine, py::arg("name"), R"(
                  Select and set the engine for simulation. The list of available engines is provided by function get_engine_names().

                  :param str name: The name of the engine to be selected.
                  :returns: The engine created by factory method
                  :rtype: netlist_simulator_controller.SimulationEngine or None
              )")

            .def("run_simulation", &NetlistSimulatorController::run_simulation, R"(
                  Run the simulation.

                  :returns: ``True`` if all simulation steps could be processed successfully, ``False`` otherwise
                  :rtype: bool
             )")

            .def("initialize", &NetlistSimulatorController::initialize, R"(
                Does nothing. Kept because existing scripts call it.

                There is nothing to initialize since simulation moved to an external engine, and gates and clocks may still be added afterwards.
            )")

            .def("simulate", &NetlistSimulatorController::simulate, py::arg("picoseconds"), R"(
                Simulate for a specific period, advancing the internal state.
                Use \p set_input to control specific signals.

                :param int picoseconds: The duration to simulate.
            )")

            .def("reset", &NetlistSimulatorController::reset, R"(
                Reset the simulator state, i.e., treat all signals as unknown.
                Does not remove gates/nets from the simulation set.
            )")

            .def("import_vcd", &NetlistSimulatorController::import_vcd, py::arg("filename"), py::arg("filter"), R"(
                Import VCD file and convert content into SALEAE format.

                :param str filename: filename of VCD file to be parsed.
                :param hal_py.FilterInputFlag filter: filter to select waveform data from file.
            )")

            .def("import_csv", &NetlistSimulatorController::import_csv, py::arg("filename"), py::arg("filter"), py::arg("timescale") = 1000000000, R"(
                Parse CVS data as simulation input.

                :param str filename: filename of CSV file to be parsed.
                :param hal_py.FilterInputFlag filter: filter to select waveform data from file.
                :param int timescale: multiplicator for values in time column.
            )")

            .def("import_saleae", &NetlistSimulatorController::import_saleae, py::arg("dirname"), py::arg("lookupTable"), py::arg("timescale") = 1000000000, R"(
                Import nets given by lookup table from SALEAE directory.

                :param str dirname: directory to import files from.
                :param dict[hal_py.Net,int] lookupTable: mapping nets to be imported with saleae file index.
                :param int timescale: multiplication factor for time value if SALEAE data in float format.
            )")

            .def("import_simulation", &NetlistSimulatorController::import_simulation, py::arg("dirname"), py::arg("filter"), py::arg("timescale") = 1000000000, R"(
                Imports nets from simulation working directory. Existing saleae directory required to nets with binary data.

                :param str dirname: directory to import files from.
                :param hal_py.FilterInputFlag filter: filter to select waveform data for import.
                :param int timescale: multiplication factor for time value if SALEAE data in float format.
            )")

            .def("get_working_directory", &NetlistSimulatorController::get_working_directory, R"(
                Get the working directory.

                :returns: The working directory of the controller.
                :rtype: str
            )")

            .def("set_saleae_timescale", &NetlistSimulatorController::set_saleae_timescale, py::arg("timescale") = 1000000000, R"(
                Set timescale when parsing SALEAE float values.

                :param str filename: filename of CSV file to be parsed.
                :param int timescale: multiplicator for values in time column.
            )")

            .def("generate_vcd", &NetlistSimulatorController::generate_vcd, py::arg("path"), py::arg("start_time") = 0, py::arg("end_time") = 0, py::arg("nets") = std::set<u32>(), R"(
                Generates the a VCD file for parts the simulated netlist.

                :param hal_py.hal_path path: The path to the VCD file.
                :param int start_time: Start of the timeframe to write to the file (in picoseconds).
                :param int end_time: End of the timeframe to write to the file (in picoseconds).
                :param set[hal_py.Net] nets: Nets to include in the VCD file.
                :returns: ``True`` if the file gerneration was successful, ``False`` otherwise.
                :rtype: bool
            )")

            .def("get_waveform_by_net", &NetlistSimulatorController::get_waveform_by_net, py::arg("net"), R"(
                Getter for a single waveform.

                :param hal_py.Net net: The net waveform is associated with.
                :returns: The waveform object.
                :rtype: netlist_simulator_controller.WaveData
            )")

            .def("get_waveform_group_by_id", &NetlistSimulatorController::get_waveform_group_by_id, py::arg("id"), R"(
                Getter for waveform group.

                :param int id: Waveform group id.
                :returns: The waveform group object.
                :rtype: hal_py.WaveDataGroup
            )")

            .def("get_waveform_boolean_by_id", &NetlistSimulatorController::get_waveform_boolean_by_id, py::arg("id"), R"(
                Getter for boolean waveform.

                :param int id: Boolean waveform id.
                :returns: The boolean waveform object.
                :rtype: hal_py.WaveDataBoolean
            )")

            .def("get_trigger_time_by_id", &NetlistSimulatorController::get_trigger_time_by_id, py::arg("id"), R"(
                Getter for trigger time.

                :param int id: Trigger time id.
                :returns: The trigger time object which derives from WaveData.
                :rtype: hal_py.WaveDataTrigger
            )")

            .def("rename_waveform", &NetlistSimulatorController::rename_waveform, py::arg("wave"), py::arg("name"), R"(
                Rename waveform and emit 'renamed' signal.

                :param netlist_simulator_controller.WaveData wave: Waveform to be renamed.
                :param str name: New name for waveform.
            )");

        py::class_<WaveEvent>(m, "WaveEvent")
            .def(py::init<>(), R"(Construct a new event.)")

            .def_readwrite("affected_net", &WaveEvent::affected_net, R"(
                The net affected by the event.

                :type: hal_py.Net
            )")

            .def_readwrite("new_value", &WaveEvent::new_value, R"(
                The new value caused by the event.

                :type: hal_py.BooleanFunction.Value
            )")

            .def_readwrite("time", &WaveEvent::time, R"(
                The time of the event.

                :type: int
            )")

            .def_readwrite("id", &WaveEvent::id, R"(
                The unique ID of the event.

                :type: int
            )")

            .def(py::self == py::self, R"(
                Tests whether two events are equal.

                :returns: ``True`` when both events are equal, ``False`` otherwise.
                :rtype: bool
            )")

            .def(py::self < py::self, R"(
                Tests whether one event happened before the other.
         
                :returns: ``True`` when this event happened before the other, ``False`` otherwise.
                :rtype: bool
            )");

        py::class_<SimulationEngine, RawPtrWrapper<SimulationEngine>> py_simulation_engine(m, "SimulationEngine", R"(
             The engine which does the active part of the simulation as seperate process or thread.
        )");

        py_simulation_engine.def("name", &SimulationEngine::name, R"(
                Get the name of the engine.

                :returns: The name of the engine.
                :rtype: str
        )");

        py_simulation_engine.def("get_state", &SimulationEngine::get_state, R"(
                Get the state of the engine.

                :returns: The state of the engine (Preparing=2, Running=1, Done=0, Failed=-1)
                :type: int
        )");

        py_simulation_engine.def("get_working_directory", &SimulationEngine::get_working_directory, R"(
                Get the working directory.

                :returns: The working directory of the engine.
                :rtype: str
        )");

        py_simulation_engine.def("set_engine_property", &SimulationEngine::set_engine_property, py::arg("key"), py::arg("value"), R"(
                Set property value for engines internal use.
                :param str key: The property name.
                :param str value: The property value.
        )");

        py::class_<WaveData, RawPtrWrapper<WaveData>> py_wave_data(m, "WaveData", R"(
                Waveform data.
        )");

        py_wave_data.def("get_name", &WaveData::get_name, R"(
                Get the name of waveform net.

                :returns: The name of the waveform.
                :rtype: str
        )");

        py_wave_data.def("get_id", &WaveData::id, R"(
                Get the ID of waveform net.

                :returns: The ID of the waveform.
                :rtype: int
        )");

        py_wave_data.def("get_value_at", &WaveData::get_value_at, py::arg("time"), R"(
                Get the waveform value at time.

                :param int time: Time value.
                :returns: The waveform value.
                :rtype: int
        )");

        py_wave_data.def("get_events", &WaveData::get_events, py::arg("t0") = 0, R"(
                Get up to maximum loadable waveform events.

                :param int t0: Optional start time, only events t>=t0 will be returned.
                :returns: Waveform events.
                :rtype: list[tuple(int,int)]
        )");

        py_wave_data.def("get_triggered_events", &WaveData::get_triggered_events, py::arg("trigger"), py::arg("t0") = 0, R"(
                Get waveform events for trigger time set.

                :param hal_py.WaveDataTrigger trigger: Trigger time set.
                :param int t0: Optional start time, only events t>=t0 will be returned.
                :returns: Waveform events.
                :rtype: list[tuple(int,int)]
        )");

        py::class_<WaveDataGroup, WaveData, RawPtrWrapper<WaveDataGroup>> py_wave_data_group(m, "WaveDataGroup", R"(
                Waveform data group.
        )");

        py_wave_data_group.def("add_waveform", &WaveDataGroup::add_waveform, py::arg("wave"), R"(
                Add waveform to existing waveform group.

                :param netlist_simulator_controller.WaveData wave: Waveform to be added.
        )");

        py_wave_data_group.def("remove_waveform", &WaveDataGroup::remove_waveform, py::arg("wave"), R"(
                Remove waveform from waveform group.

                :param netlist_simulator_controller.WaveData wave: Waveform to be removed.
        )");

        py_wave_data_group.def("get_waveforms", &WaveDataGroup::get_waveforms, borrowed(), R"(
                Get list of waveforms contained by group.

                :rtype: list[netlist_simulator_controller.WaveData]
        )");

        py::class_<WaveDataBoolean, WaveData, RawPtrWrapper<WaveDataBoolean>> py_wave_data_boolean(m, "WaveDataBoolean", R"(
                Boolean Waveform (combines several waveform by boolean operation).
        )");

        py::class_<WaveDataTrigger, WaveData, RawPtrWrapper<WaveDataTrigger>> py_wave_data_trigger(m, "WaveDataTrigger", R"(
                Trigger time set (derived from WaveData).
        )");

        py_wave_data_trigger.def("set_filter_wave", &WaveDataTrigger::set_filter_wave, py::arg("wave"), R"(
                Add wave which works as filter allowing trigger only upon value one.

                :param netlist_simulator_controller.WaveData wave: Regular or boolean waveform as filter.
        )");
#ifndef PYBIND11_MODULE
        return m.ptr();
#endif    // PYBIND11_MODULE
    }
}    // namespace hal
