// Create functions at addresses listed (hex, one per line) in the file given as script arg.
// @category SR2000
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import java.nio.file.Files;
import java.nio.file.Paths;

public class SeedFunctions extends GhidraScript {
	@Override
	public void run() throws Exception {
		int n = 0;
		for (String line : Files.readAllLines(Paths.get(getScriptArgs()[0]))) {
			line = line.trim();
			if (line.isEmpty() || line.startsWith("#"))
				continue;
			String[] parts = line.split("\\s+", 2);
			Address a = toAddr(Long.parseLong(parts[0], 16));
			disassemble(a);
			if (getFunctionAt(a) == null)
				createFunction(a, parts.length > 1 ? parts[1] : null);
			n++;
		}
		println("seeded " + n);
	}
}
