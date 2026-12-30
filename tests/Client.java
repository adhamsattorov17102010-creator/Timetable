package TT_PACKAGE;
import java.io.*;
import java.nio.file.*;
import org.json.*;
import static java.nio.charset.StandardCharsets.UTF_8;
public class Client {
    public static void main(String[] args)throws Exception{
        Path storage=Paths.get(args[0]);
        Station st=new Station(Files.exists(storage)?new String(Files.readAllBytes(storage),UTF_8):"{}");
        BufferedReader lines=new BufferedReader(new InputStreamReader(System.in,UTF_8));
        String row;
        while((row=lines.readLine())!=null){
            JSONObject q=new JSONObject(row);
            JSONObject r=st.run(q.getString("cmd"),q);
            Files.write(storage,st.save().getBytes(UTF_8));
            System.out.println(r.put("seq",q.optInt("seq")));
        }
    }
}
