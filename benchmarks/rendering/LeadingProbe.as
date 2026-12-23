package {
import flash.display.*;
import flash.text.*;
[SWF(width="950", height="560", frameRate="25")]
public class LeadingProbe extends Sprite {
public function LeadingProbe(){
 stage.color=0xE2E4ED;
 for(var row:int=0; row<6;row++){
  for(var col:int=0;col<4;col++){
   var t:TextField=new TextField();
   var fonts:Array=["Arial","Verdana","Times New Roman","Courier New"];
   var fmt:TextFormat=new TextFormat(fonts[col],14,0x101535);
   fmt.leading=row*2-2;
   t.defaultTextFormat=fmt;
   t.multiline=true;
   t.text="Abg 98 Éç Work\nYo 01 Égj\nThird line qQg";
   t.width=225;t.height=85;t.x=7+col*237;t.y=7+row*92;
   addChild(t);
  }
 }
}
}
}