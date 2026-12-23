package {
import flash.display.*;
import flash.text.*;
import flash.geom.*;
[SWF(width="950", height="560", frameRate="25")]
public class TextRaster extends Sprite {
public function TextRaster(){
 stage.color=0x343448;
 var group:Sprite=new Sprite();
 for(var row:int=0; row<6;row++){
  for(var col:int=0;col<4;col++){
   var t:TextField=new TextField();
   var fonts:Array=["Arial","Verdana","Times New Roman","Courier New"];
   var fmt:TextFormat=new TextFormat(fonts[col],14+row,0x101535,row==3,false);
   fmt.leading=row%3*2;fmt.align=col==1?"center":col==2?"right":"left";
   t.defaultTextFormat=fmt;t.multiline=true;t.wordWrap=true;
   t.background=true;t.backgroundColor=0xDCEDFC;
   t.border=row%2==1;t.borderColor=0x1199AA;
   t.width=219;t.height=77;t.x=7+col*237;t.y=7+row*92;
   if(row==2||row==4)t.htmlText="Hello <b>AS3 !</b><br><font color='#D92935'>En couleur</font> et <u>toi</u>";
   else if(row==5)t.text="Le ciel change au fil de la journée…";
   else t.text="Abg 98 Éç Work\nYo 01 Égj\nThird line qQg";
   group.addChild(t);
  }
 }
 var pixels:BitmapData=new BitmapData(950,560,true,0);
 pixels.draw(group);
 addChild(new Bitmap(pixels));
}
}
}