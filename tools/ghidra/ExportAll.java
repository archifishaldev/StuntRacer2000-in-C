// Export decompiled C of every function to <arg0>/decomp.c and a function list to <arg0>/functions.txt.
// @category SR2000
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.Function;
import java.io.PrintWriter;

public class ExportAll extends GhidraScript {
	@Override
	public void run() throws Exception {
		String dir = getScriptArgs()[0];
		DecompInterface di = new DecompInterface();
		di.openProgram(currentProgram);
		try (PrintWriter c = new PrintWriter(dir + "/decomp.c");
		     PrintWriter l = new PrintWriter(dir + "/functions.txt")) {
			for (Function f : currentProgram.getFunctionManager().getFunctions(true)) {
				long size = f.getBody().getNumAddresses();
				l.printf("%08X %6d %s%n", f.getEntryPoint().getOffset(), size, f.getName());
				DecompileResults r = di.decompileFunction(f, 60, monitor);
				c.printf("/* ==== %08X %s (%d bytes) ==== */%n", f.getEntryPoint().getOffset(), f.getName(), size);
				c.println(r.decompileCompleted() ? r.getDecompiledFunction().getC() : "/* decompile failed */");
			}
		}
		di.dispose();
	}
}
